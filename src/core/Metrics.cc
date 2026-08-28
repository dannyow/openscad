#include "core/Metrics.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

#include "core/Part.h"
#include "core/Tree.h"
#include "core/node.h"
#include "geometry/Geometry.h"
#include "geometry/GeometryEvaluator.h"
#include "geometry/Polygon2d.h"
#include "geometry/linalg.h"
#include "json/json.hpp"
#ifdef ENABLE_MANIFOLD
#include <manifold/manifold.h>

#include "core/enums.h"
#include "geometry/manifold/ManifoldGeometry.h"
#include "geometry/manifold/manifoldutils.h"
#endif  // ENABLE_MANIFOLD

namespace {

nlohmann::json pointJson(const Vector3d& v)
{
  return nlohmann::json::array({v.x(), v.y(), v.z()});
}

/*
 * [[min], [max]], not {min, max, size}: a caller comparing two runs wants
 * numbers it can subtract, and size is min and max already.
 */
nlohmann::json boxJson(const BoundingBox& bb, unsigned int dimensions)
{
  if (dimensions == 2) {
    return nlohmann::json::array({nlohmann::json::array({bb.min().x(), bb.min().y()}),
                                  nlohmann::json::array({bb.max().x(), bb.max().y()})});
  }
  return nlohmann::json::array({pointJson(bb.min()), pointJson(bb.max())});
}

#ifdef ENABLE_MANIFOLD

/*
 * The centroid of the solid the mesh bounds, by the divergence theorem: every
 * triangle contributes the signed volume of the tetrahedron it makes with the
 * origin, weighted by that tetrahedron's own centroid.
 *
 * The one figure here the backend does not already answer for -- Manifold
 * exposes volume, area, bounds, genus and status, but no first moment -- so it
 * is computed, once, over the mesh Manifold measured the volume of. That is
 * deliberate: a centroid taken from a differently triangulated copy of the
 * same solid would be right and yet not quite agree with the volume beside it.
 *
 * The vertices are shifted to the middle of the bounding box first. The
 * tetrahedra are anchored at the origin, so for a part sitting a metre away
 * their volumes are enormous and nearly cancel, and the answer loses the
 * significant digits the caller came for. Shifting makes the terms the size of
 * the part itself; the shift is exact and comes back out at the end.
 */
bool meshCentroid(const manifold::Manifold& mani, const BoundingBox& bb, Vector3d& centroid)
{
  const manifold::MeshGL64 mesh = mani.GetMeshGL64();
  const Vector3d origin = bb.center();
  const uint64_t stride = mesh.numProp;

  const auto point = [&](uint64_t vertex) {
    const size_t base = static_cast<size_t>(vertex) * stride;
    return Vector3d(mesh.vertProperties[base] - origin.x(),
                    mesh.vertProperties[base + 1] - origin.y(),
                    mesh.vertProperties[base + 2] - origin.z());
  };

  double volume6 = 0.0;
  Vector3d moment = Vector3d::Zero();
  for (size_t t = 0; t + 2 < mesh.triVerts.size(); t += 3) {
    const Vector3d a = point(mesh.triVerts[t]);
    const Vector3d b = point(mesh.triVerts[t + 1]);
    const Vector3d c = point(mesh.triVerts[t + 2]);
    const double signed6 = a.dot(b.cross(c));
    volume6 += signed6;
    moment += signed6 * (a + b + c);
  }
  if (volume6 == 0.0) {
    return false;
  }
  // volume = volume6 / 6 and each tetrahedron's centroid is (a + b + c) / 4,
  // so the sixths cancel and a quarter is left.
  centroid = moment / (4.0 * volume6) + origin;
  return true;
}

nlohmann::json measure3d(const std::shared_ptr<const Geometry>& geom)
{
  auto mani = std::dynamic_pointer_cast<const ManifoldGeometry>(geom);
  if (!mani) {
    // A model with no boolean in it never reaches the backend -- the root
    // geometry of `cube(10);` is the PolySet the primitive made. Converting is
    // what turns it into something the backend can answer for, and it is the
    // same conversion an export would do a moment later.
    mani = ManifoldUtils::createManifoldFromGeometry(geom);
  }
  if (!mani || mani->isEmpty()) {
    return nullptr;
  }

  const manifold::Manifold& object = mani->getManifold();
  const BoundingBox bb = mani->getBoundingBox();

  nlohmann::json out;
  out["bbox"] = boxJson(bb, 3);
  out["volume_mm3"] = object.Volume();
  out["area_mm2"] = object.SurfaceArea();
  Vector3d centroid;
  if (meshCentroid(object, bb, centroid)) {
    out["centroid"] = pointJson(centroid);
  } else {
    out["centroid"] = nullptr;
  }
  // Watertight, ε-valid, and oriented -- the property a slicer needs and the
  // one an agent otherwise exports a mesh to ask trimesh about.
  out["manifold"] = mani->isManifold();
  // Free from the backend, and the number that catches a solid which is
  // watertight and still wrong: a plate that should be genus 0 and reports 3
  // has two holes through it nobody asked for. Manifold's definition is
  // 1 - χ/2 over the whole mesh rather than per shell, so a model that falls
  // into n disconnected pieces reads n - 1 lower than the sum of their genera
  // -- two separate solid blocks report -1.
  out["genus"] = object.Genus();
  out["triangles"] = object.NumTri();
  out["vertices"] = object.NumVert();
  return out;
}

#endif  // ENABLE_MANIFOLD

/*
 * A 2D result reports what it has: an area and a bounding rectangle. No
 * volume key rather than a volume of zero, which is a number a caller can
 * divide by and a lie about a shape that has no thickness to begin with.
 */
nlohmann::json measure2d(const Polygon2d& poly)
{
  nlohmann::json out;
  out["bbox"] = boxJson(poly.getBoundingBox(), 2);
  out["area_mm2"] = poly.area();
  out["outlines"] = poly.outlines().size();
  return out;
}

nlohmann::json measure(const std::shared_ptr<const Geometry>& geom)
{
  if (!geom || geom->isEmpty()) {
    return nullptr;
  }
  if (const auto poly = std::dynamic_pointer_cast<const Polygon2d>(geom)) {
    return measure2d(*poly);
  }
#ifdef ENABLE_MANIFOLD
  if (const auto list = std::dynamic_pointer_cast<const GeometryList>(geom)) {
    // Separate objects, as a 3MF export or a lazy union leaves them. "Overall"
    // has to mean the whole model, so they are joined: adding the volumes up
    // would count anything two of them share twice, and reporting the largest
    // would be a different lie.
    return measure3d(
      ManifoldUtils::applyOperator3DManifold(list->flatten(), OpenSCADOperator::UNION));
  }
  return measure3d(geom);
#else
  nlohmann::json out;
  out["bbox"] = boxJson(geom->getBoundingBox(), 3);
  out["triangles"] = geom->numFacets();
  return out;
#endif  // ENABLE_MANIFOLD
}

nlohmann::json named(nlohmann::json entry, const std::string& name)
{
  if (entry.is_null()) {
    entry = nlohmann::json::object();
  }
  entry["name"] = name;
  return entry;
}

/*
 * The parts, from whichever of the two shapes the run left them in.
 *
 * A run that split the tree (3MF) already has one geometry per part, each
 * carrying the tag it came from, so they are simply read off. A run that did
 * not -- an STL export, where splitting the tree would change the file -- has
 * the standalone copies Mode::observe assembled instead, and those still have
 * to be put through the geometry stage. They share their subtrees with the
 * model that was just rendered, so nearly all of that is a cache lookup.
 */
nlohmann::json measureParts(const std::shared_ptr<const Geometry>& geom,
                            const std::string& documentPath)
{
  nlohmann::json parts = nlohmann::json::array();

  // No geometry means the run never entered the geometry stage -- an echo or a
  // csg export. Measuring the parts would be the only geometry in the run, and
  // an answer about the parts of a model whose overall is null is not one
  // anybody asked this command line for.
  if (!geom) {
    return parts;
  }

  if (const auto list = std::dynamic_pointer_cast<const GeometryList>(geom)) {
    for (const auto& item : list->getChildren()) {
      if (const auto *tagged = dynamic_cast<const PartNode *>(item.first.get())) {
        parts.push_back(named(measure(item.second), tagged->partName));
      }
    }
    if (!parts.empty()) {
      return parts;
    }
  }

  for (const auto& observed : PartRegistry::instance().observed()) {
    Tree tree(observed.node, documentPath);
    GeometryEvaluator evaluator(tree);
    constexpr bool allownef = true;
    parts.push_back(
      named(measure(evaluator.evaluateGeometry(*observed.node, allownef)), observed.name));
  }
  return parts;
}

}  // namespace

void export_metrics(std::ostream& stream, const std::shared_ptr<const Geometry>& geom,
                    const std::string& documentPath)
{
  nlohmann::json metrics;
  metrics["overall"] = measure(geom);

  // Omitted rather than empty when nothing is tagged: a model with no part()
  // in it has one part, and it is already reported as the overall.
  const nlohmann::json parts = measureParts(geom, documentPath);
  if (!parts.empty()) {
    metrics["parts"] = parts;
  }

  stream << metrics << "\n";
}
