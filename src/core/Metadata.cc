#include "core/Metadata.h"

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "RenderStatistic.h"
#include "core/Arguments.h"
#include "core/Builtins.h"
#include "core/Identifier.h"
#include "core/ModuleInstantiation.h"
#include "core/NativeFallbacks.h"
#include "core/Parameters.h"
#include "core/TransformNode.h"
#include "core/Value.h"
#include "core/module.h"
#include "core/node.h"
#include "geometry/linalg.h"
#include "io/fileutils.h"
#include "json/json.hpp"
#include "utils/printutils.h"

MetadataRegistry& MetadataRegistry::instance()
{
  static MetadataRegistry registry;
  return registry;
}

void MetadataRegistry::clear() { this->records_.clear(); }

size_t MetadataRegistry::add(DimRecord record)
{
  this->records_.push_back(std::move(record));
  return this->records_.size() - 1;
}

namespace {

/*
 * Descends carrying the transform accumulated above, resolving the dim nodes
 * it meets and dropping them from their parent on the way back out.
 *
 * The dim nodes are removed in one pass over each child list rather than by
 * erasing as we go, so a model with many records does not turn the walk
 * quadratic.
 */
void resolveNode(const std::shared_ptr<AbstractNode>& node, const Transform3d& matrix,
                 std::vector<DimRecord>& records)
{
  auto& children = node->children;
  auto keep = children.begin();
  for (auto it = children.begin(); it != children.end(); ++it) {
    if (const auto dim = std::dynamic_pointer_cast<DimNode>(*it)) {
      auto& record = records[dim->record];
      if (record.hasAnchors) {
        record.from = matrix * record.from;
        record.to = matrix * record.to;
      }
      continue;
    }

    // Extrusions transform their children too, but from two dimensions into
    // three, so there is no matrix to carry: an anchor written inside one is
    // recorded in the sketch's own frame.
    if (const auto *transform = dynamic_cast<const TransformNode *>(it->get())) {
      resolveNode(*it, matrix * transform->matrix, records);
    } else {
      resolveNode(*it, matrix, records);
    }

    if (keep != it) {
      *keep = std::move(*it);
    }
    ++keep;
  }
  children.erase(keep, children.end());
}

}  // namespace

void MetadataRegistry::resolve(const std::shared_ptr<AbstractNode>& root)
{
  if (this->records_.empty() || !root) {
    return;
  }
  resolveNode(root, Transform3d::Identity(), this->records_);
}

namespace {

nlohmann::json anchorJson(const Vector3d& v)
{
  return nlohmann::json::array({v.x(), v.y(), v.z()});
}

/*
 * The phase names RenderStatistic prints are for people; these keys are for
 * the studio, and are the four stages it can act on. A phase the run did not
 * enter is left out rather than reported as zero.
 */
const char *phaseKey(const std::string& name)
{
  if (name == RenderStatistic::PHASE_PARSING) return "parse_ms";
  if (name == RenderStatistic::PHASE_EVALUATION) return "script_ms";
  if (name == RenderStatistic::PHASE_GEOMETRY) return "geometry_ms";
  if (name == RenderStatistic::PHASE_EXPORT) return "export_ms";
  return nullptr;
}

}  // namespace

void export_meta(std::ostream& stream, const RenderStatistic& statistic)
{
  nlohmann::json dims = nlohmann::json::array();
  for (const auto& record : MetadataRegistry::instance().records()) {
    nlohmann::json dim;
    dim["label"] = record.label;
    if (record.hasValue) {
      dim["value"] = record.value;
    } else {
      dim["value"] = nullptr;
    }
    if (!record.units.empty()) {
      dim["units"] = record.units;
    }
    if (record.hasAnchors) {
      dim["anchors"] = nlohmann::json::array({anchorJson(record.from), anchorJson(record.to)});
    }
    dim["src"] = {{"file", record.file}, {"line", record.line}};
    dims.push_back(std::move(dim));
  }

  nlohmann::json phases;
  for (const auto& phase : statistic.phaseTimes()) {
    if (const char *key = phaseKey(phase.name)) {
      phases[key] = phase.ms.count();
    }
  }

  /*
   * Which channels actually fired, so a caller can assert on it instead of
   * inferring health from an empty list. An absent dim record and a displaced
   * dim() builtin look identical in "dims"; here they do not.
   */
  nlohmann::json channels;
  channels["dim"] = NativeFallbacks::instance().channelActive("dim");
  channels["part"] = NativeFallbacks::instance().channelActive("part");

  nlohmann::json meta;
  meta["dims"] = std::move(dims);
  meta["channels"] = std::move(channels);
  meta["phases"] = std::move(phases);
  stream << meta << "\n";
}

static std::shared_ptr<AbstractNode> builtin_dim(const ModuleInstantiation *inst, Arguments arguments)
{
  static const std::vector<Identifier> required{"label", "value"};
  static const std::vector<Identifier> optional{"from", "to", "units"};
  Parameters parameters =
    Parameters::parse(std::move(arguments), inst->location(), required, optional);

  DimRecord record;
  record.label = parameters["label"].toString();
  if (!parameters["value"].getDouble(record.value)) {
    record.hasValue = false;
    LOG(message_group::Warning, inst->location(), parameters.documentRoot(),
        "dim(%1$s) value is not a number", parameters["label"].toEchoStringNoThrow());
  }
  if (parameters.contains("units")) {
    record.units = parameters["units"].toString();
  }

  // Both ends or neither: half an anchor locates nothing, and silently keeping
  // it would hand the studio a record it cannot draw.
  const auto& from = parameters["from"];
  const auto& to = parameters["to"];
  if (from.type() != Value::Type::UNDEFINED || to.type() != Value::Type::UNDEFINED) {
    if (from.getVec3(record.from[0], record.from[1], record.from[2], 0.0) &&
        to.getVec3(record.to[0], record.to[1], record.to[2], 0.0)) {
      record.hasAnchors = true;
    } else {
      LOG(message_group::Warning, inst->location(), parameters.documentRoot(),
          "dim(%1$s) needs both from and to as 3-vectors to record an anchor",
          parameters["label"].toEchoStringNoThrow());
    }
  }

  record.file = fs_uncomplete(inst->location().filePath(), parameters.documentRoot()).generic_string();
  record.line = inst->location().firstLine();

  return std::make_shared<DimNode>(inst, MetadataRegistry::instance().add(std::move(record)));
}

void register_builtin_metadata()
{
  Builtins::init("dim", new BuiltinModule(builtin_dim),
                 {
                   "dim(label, value)",
                   "dim(label, value, from, to)",
                   "dim(label, value, from, to, units)",
                 });
}
