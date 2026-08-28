#include "core/PartGeometry.h"

#include <memory>
#include <string>
#include <vector>

#include "core/Part.h"
#include "core/Tree.h"
#include "core/node.h"
#include "geometry/Geometry.h"
#include "geometry/GeometryEvaluator.h"

std::vector<PartGeometry> part_geometries(const std::shared_ptr<const Geometry>& geom,
                                          const std::string& documentPath)
{
  std::vector<PartGeometry> parts;

  if (!geom) {
    return parts;
  }

  if (const auto list = std::dynamic_pointer_cast<const GeometryList>(geom)) {
    for (const auto& item : list->getChildren()) {
      if (const auto *tagged = dynamic_cast<const PartNode *>(item.first.get())) {
        parts.push_back({tagged->partName, item.second});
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
    parts.push_back({observed.name, evaluator.evaluateGeometry(*observed.node, allownef)});
  }
  return parts;
}
