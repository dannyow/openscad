#include "core/Clashes.h"

#include <cstddef>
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
 * bore -- and the honest answer for them is "no interference". Usually that is
 * what comes back: the backend snaps coincident faces and hands over an empty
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
 * volume_mm3 is reported as measured either way. The threshold decides what
 * `touching` says; it never edits the number a caller might want to plot, and
 * a caller who disagrees with the threshold can apply their own to it.
 */
constexpr double touching_threshold_mm3 = 1e-6;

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
   * reported, with the zero that is the truth about a solid that isn't there.
   */
  std::vector<std::shared_ptr<const ManifoldGeometry>> solids;
  solids.reserve(parts.size());
  for (const auto& part : parts) {
    solids.push_back(asManifold(part.geom));
  }

  for (size_t a = 0; a < parts.size(); ++a) {
    for (size_t b = a + 1; b < parts.size(); ++b) {
      double volume = 0.0;
      if (solids[a] && solids[b]) {
        const ManifoldGeometry shared = *solids[a] * *solids[b];
        if (!shared.isEmpty()) {
          volume = shared.getManifold().Volume();
        }
      }
      nlohmann::json entry;
      entry["a"] = parts[a].name;
      entry["b"] = parts[b].name;
      entry["volume_mm3"] = volume;
      entry["touching"] = volume > touching_threshold_mm3;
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
