#include "core/Clashes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "core/PartGeometry.h"
#include "geometry/Geometry.h"
#include "json/json.hpp"
#ifdef ENABLE_MANIFOLD
#include "core/enums.h"
#include "geometry/manifold/ManifoldGeometry.h"
#include "geometry/manifold/manifoldutils.h"
#endif  // ENABLE_MANIFOLD

namespace {

#ifdef ENABLE_MANIFOLD

/*
 * Below this volume an overlap is not something anybody printed, and is more
 * likely to be arithmetic than geometry.
 *
 * Two parts that share a surface rather than a volume are the normal state of
 * an assembly -- a deck band sitting on the plinth, a pin bottoming out in its
 * bore. Usually the backend snaps the coincident faces and hands over an empty
 * solid. But "coincident" is a property of the coordinates, and two faces the
 * script arrived at by different arithmetic can land a bit or two apart. What
 * survives is then a sliver with no thickness worth the name, and the volume
 * reported for it is whichever way the triangulation of a degenerate shell
 * happened to fall -- it can even come out negative.
 *
 * Measured, on the two models this was built against: the reference miniature's
 * white and black plates, which are exact complements across one plane, come
 * out at -2.4e-12 mm3, and two 10 mm cubes sharing a face come out at exactly
 * 0. A real interference on the same model -- its head sunk half a millimetre
 * into its own deck -- is 0.227 mm3. Eleven orders of magnitude separate them.
 *
 * 1e-6 mm3 is a cube ten micrometres on a side: three orders of magnitude
 * below anything a 0.4 mm nozzle can express, and six above the noise. It is
 * deliberately absolute rather than a fraction of the parts' volumes, because
 * the smallest interference worth reporting is set by the printer and not by
 * how big the model happens to be.
 *
 * overlap_mm3 is reported as measured either way -- never clamped, so a caller
 * who disagrees with the threshold can apply their own to the number.
 */
constexpr double overlap_threshold_mm3 = 1e-6;

/*
 * And below this distance two surfaces are in contact rather than apart.
 *
 * The volume threshold above cannot carry this on its own, because an empty
 * intersection is the answer to two different questions. Solids half a
 * millimetre apart intersect in nothing; so do solids resting exactly against
 * each other, whenever the backend does snap their faces. The volume is 0 in
 * both cases, and the difference -- will this fuse on the printer, or is it
 * the clearance the mechanism runs on -- is the whole reason the channel
 * exists. So an empty intersection is followed by a distance query, and the
 * distance is what separates the two.
 *
 * 1e-6 mm is a nanometre. Coordinates a model reaches by different arithmetic
 * -- a face placed at h, and a face placed at 2*h - h -- differ by a few units
 * in the last place, some 1e-13 mm on a part the size of a fist. A nanometre
 * is seven orders above that and five below the 0.1 mm a printer can be asked
 * for, so nothing lands between the two readings by accident.
 */
constexpr double contact_gap_mm = 1e-6;

/*
 * The part as something the backend can intersect.
 *
 * The same two cases measure3d() in Metrics.cc handles, for the same reasons:
 * a model with no boolean in it never reaches the backend and arrives as the
 * PolySet its primitive made, and a split run's part can be a list of separate
 * objects that has to be unioned before it is one solid.
 */
std::shared_ptr<const ManifoldGeometry> asManifold(const std::shared_ptr<const Geometry>& geom)
{
  if (!geom || geom->isEmpty()) {
    return nullptr;
  }
  if (const auto list = std::dynamic_pointer_cast<const GeometryList>(geom)) {
    return ManifoldUtils::applyOperator3DManifold(list->flatten(), OpenSCADOperator::UNION);
  }
  if (auto mani = std::dynamic_pointer_cast<const ManifoldGeometry>(geom)) {
    return mani;
  }
  return ManifoldUtils::createManifoldFromGeometry(geom);
}

/*
 * The part's vertices, pulled out once and kept.
 *
 * They are wanted only to bound the distance search below, but getting at them
 * copies the whole mesh out of the backend, so it is done once per part rather
 * than once per pair -- there are n parts and n(n-1)/2 pairs.
 */
std::vector<manifold::vec3> vertices_of(const ManifoldGeometry& geom)
{
  std::vector<manifold::vec3> points;
  points.reserve(geom.numVertices());
  geom.foreachVertexUntilTrue([&](const manifold::vec3& pt) {
    points.push_back(pt);
    return false;
  });
  return points;
}

double distance_squared(const manifold::vec3& p, const manifold::vec3& q)
{
  const double dx = p.x - q.x;
  const double dy = p.y - q.y;
  const double dz = p.z - q.z;
  return dx * dx + dy * dy + dz * dz;
}

manifold::vec3 nearest_point(const std::vector<manifold::vec3>& points, const manifold::vec3& to)
{
  manifold::vec3 best = points.front();
  double bestDistance = std::numeric_limits<double>::infinity();
  for (const auto& point : points) {
    const double d = distance_squared(point, to);
    if (d < bestDistance) {
      bestDistance = d;
      best = point;
    }
  }
  return best;
}

/*
 * An upper bound on the distance between two parts, cheaply.
 *
 * Manifold's distance query takes a search length, and dilates every face box
 * of one mesh by it before asking the other's bounding volume hierarchy what
 * that could reach. Pass a length near the true answer and only the facing
 * surfaces are ever compared; pass one much larger -- the diagonal of the two
 * parts together, say, which is the only bound available without looking at
 * the geometry -- and every box overlaps every box, which on a 55k-triangle
 * model is three billion triangle pairs. The bound is not a detail; it is what
 * makes the query affordable.
 *
 * The distance between any vertex of one part and any vertex of the other is
 * an upper bound on the distance between their surfaces, because the vertices
 * lie on the surfaces. Walking that pair downhill -- nearest vertex of A to a
 * point of B, nearest vertex of B to that, and back again -- settles in a
 * couple of rounds onto something within about one triangle edge of the true
 * answer, at O(n) per round and no boolean at all. Starting from the middle of
 * B aims the first step at the right end of A.
 *
 * It is only ever used as a search length, so a loose bound costs time and
 * never correctness: the query returns the true minimum whenever the bound
 * holds, and the bound holds by construction.
 */
double bound_distance(const std::vector<manifold::vec3>& a, const std::vector<manifold::vec3>& b)
{
  manifold::vec3 lo = b.front();
  manifold::vec3 hi = b.front();
  for (const auto& point : b) {
    lo = manifold::la::min(lo, point);
    hi = manifold::la::max(hi, point);
  }

  manifold::vec3 fromA = nearest_point(a, (lo + hi) * 0.5);
  double bound = std::numeric_limits<double>::infinity();
  for (int round = 0; round < 2; ++round) {
    const manifold::vec3 fromB = nearest_point(b, fromA);
    bound = std::min(bound, std::sqrt(distance_squared(fromA, fromB)));
    fromA = nearest_point(a, fromB);
    bound = std::min(bound, std::sqrt(distance_squared(fromA, fromB)));
  }
  return bound;
}

/*
 * How far apart two parts are, in millimetres, for parts that share no volume.
 *
 * Zero when they are in contact. The search length is the bound above, nudged
 * up so that a pair whose true distance equals the bound -- two flat faces
 * squarely opposite each other, where the nearest vertices really are the
 * nearest points -- is not read back as the search having merely run out.
 */
double gap_between(const ManifoldGeometry& a, const ManifoldGeometry& b,
                   const std::vector<manifold::vec3>& va, const std::vector<manifold::vec3>& vb)
{
  const double searchLength = bound_distance(va, vb) * 1.0001 + 1e-9;
  return a.getManifold().MinGap(b.getManifold(), searchLength);
}

/*
 * How much surface two parts in contact hold in common, in mm2.
 *
 * A patch where the two solids rest against each other is counted once in the
 * boundary of each, and not at all in the boundary of their union, where it is
 * interior. Every other piece of surface is counted once on its own part and
 * once again in the union. So the areas of the two parts, less the area of
 * their union, is twice the shared patch and nothing else.
 *
 * That holds only when the parts share no volume -- an interference would put
 * buried surface into the same subtraction -- which is exactly when it is
 * asked. It costs one more boolean, on the pairs that are in contact only.
 */
double contact_area_between(const ManifoldGeometry& a, const ManifoldGeometry& b)
{
  const ManifoldGeometry combined = a + b;
  const double area = a.getManifold().SurfaceArea() + b.getManifold().SurfaceArea() -
                      combined.getManifold().SurfaceArea();
  return area * 0.5;
}

#endif  // ENABLE_MANIFOLD

}  // namespace

void export_clashes(std::ostream& stream, const std::shared_ptr<const Geometry>& geom,
                    const std::string& documentPath)
{
  nlohmann::json pairs = nlohmann::json::array();

#ifdef ENABLE_MANIFOLD
  const std::vector<PartGeometry> parts = part_geometries(geom, documentPath);

  /*
   * Fewer than two parts is not a failure, it is an answer: a model with one
   * part, or none, has no pair that could interfere. Emitting the empty array
   * lets a caller run this over a whole directory without special-casing the
   * models that are not assemblies yet.
   *
   * The conversions are done once per part rather than once per pair -- there
   * are n of them and n(n-1)/2 pairs -- and a part that yields nothing the
   * backend can hold (empty, or a 2D result, which has no volume to share)
   * stays in the list as a null so that the pairs it appears in are still
   * reported. Those read "clear" with no distance beside it: a solid that is
   * not there shares nothing, and has no surface to measure a gap from.
   */
  std::vector<std::shared_ptr<const ManifoldGeometry>> solids;
  std::vector<std::vector<manifold::vec3>> points;
  solids.reserve(parts.size());
  points.reserve(parts.size());
  for (const auto& part : parts) {
    solids.push_back(asManifold(part.geom));
    points.push_back(solids.back() ? vertices_of(*solids.back()) : std::vector<manifold::vec3>{});
  }

  for (size_t a = 0; a < parts.size(); ++a) {
    for (size_t b = a + 1; b < parts.size(); ++b) {
      nlohmann::json entry;
      entry["a"] = parts[a].name;
      entry["b"] = parts[b].name;

      if (!solids[a] || !solids[b] || points[a].empty() || points[b].empty()) {
        entry["relation"] = "clear";
        entry["overlap_mm3"] = 0.0;
        pairs.push_back(entry);
        continue;
      }

      /*
       * Three situations a print behaves differently in, and one question
       * each.
       *
       * A non-empty intersection with a volume worth the name is
       * interpenetration: the parts occupy the same space, and on a
       * print-in-place mechanism that is a joint which comes off the bed
       * fused. A non-empty intersection with no volume is the degenerate shell
       * two coincident faces leave behind, which is contact. An empty
       * intersection is either contact whose faces the backend did snap, or a
       * clearance -- and only a distance can tell those apart, so only there
       * is one paid for.
       */
      const ManifoldGeometry shared = *solids[a] * *solids[b];
      const double overlap = shared.isEmpty() ? 0.0 : shared.getManifold().Volume();
      entry["overlap_mm3"] = overlap;

      if (std::abs(overlap) > overlap_threshold_mm3) {
        entry["relation"] = "overlap";
      } else if (!shared.isEmpty()) {
        entry["relation"] = "contact";
        entry["contact_area_mm2"] = contact_area_between(*solids[a], *solids[b]);
      } else {
        const double gap = gap_between(*solids[a], *solids[b], points[a], points[b]);
        if (gap <= contact_gap_mm) {
          entry["relation"] = "contact";
          entry["contact_area_mm2"] = contact_area_between(*solids[a], *solids[b]);
        } else {
          entry["relation"] = "clear";
          entry["gap_mm"] = gap;
        }
      }
      pairs.push_back(entry);
    }
  }
#else
  (void)geom;
  (void)documentPath;
#endif  // ENABLE_MANIFOLD

  nlohmann::json clashes;
  clashes["pairs"] = pairs;
  stream << clashes << "\n";
}
