#include "core/Part.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/Arguments.h"
#include "core/Builtins.h"
#include "core/Children.h"
#include "core/ColorNode.h"
#include "core/CsgOpNode.h"
#include "core/Identifier.h"
#include "core/ModuleInstantiation.h"
#include "core/Parameters.h"
#include "core/TransformNode.h"
#include "core/Value.h"
#include "core/enums.h"
#include "core/module.h"
#include "core/node.h"
#include "geometry/linalg.h"
#include "utils/printutils.h"

PartRegistry& PartRegistry::instance()
{
  static PartRegistry registry;
  return registry;
}

void PartRegistry::clear()
{
  this->names_.clear();
  this->observed_.clear();
  this->didSplit_ = false;
  // synthetic_ is deliberately not released here: the nodes that point at
  // those instantiations belong to the tree of the run that made them, and a
  // caller is free to still be holding it. They are a handful of small objects
  // per split, and only a split makes any.
}

namespace {

/*
 * True when a node passes its children through to an implicit union of the
 * whole model, so a tag underneath it can be lifted to the top of the tree
 * without changing what the model is.
 *
 * Everything else -- difference, intersection, hull, minkowski, render, the
 * extrusions -- combines its children into something that is not their union,
 * so a part inside one is not a separable object and is left where it is.
 */
bool isUnionTransparent(const AbstractNode& node)
{
  if (dynamic_cast<const TransformNode *>(&node) != nullptr) return true;
  if (dynamic_cast<const ColorNode *>(&node) != nullptr) return true;
  if (const auto *csg = dynamic_cast<const CsgOpNode *>(&node)) {
    return csg->type == OpenSCADOperator::UNION;
  }
  // GroupNode covers the root, the { } blocks and the part nodes themselves;
  // ListNode is what a for loop and children() hand back.
  if (dynamic_cast<const GroupNode *>(&node) != nullptr) return true;
  return dynamic_cast<const ListNode *>(&node) != nullptr;
}

struct Hoisted {
  std::shared_ptr<PartNode> node;
  Transform3d matrix;
  bool hasColor;
  Color4f color;
};

struct Walk {
  PartRegistry::Mode mode;
  std::vector<std::string> *names;
  std::vector<Hoisted> *hoisted;
  bool warned = false;
};

/*
 * One pass over the tree, carrying the transform and colour that apply where
 * it currently is.
 *
 * Children are visited before their parent is rewritten, so a tag nested
 * inside another is taken out of the inner tree first -- which is what makes
 * the innermost tag the one that owns the geometry.
 */
void walk(const std::shared_ptr<AbstractNode>& node, const Transform3d& matrix, bool hasColor,
          const Color4f& color, bool unionPure, Walk& w)
{
  std::vector<std::shared_ptr<AbstractNode>> rebuilt;
  rebuilt.reserve(node->children.size());

  for (auto& child : node->children) {
    Transform3d childMatrix = matrix;
    bool childHasColor = hasColor;
    Color4f childColor = color;
    if (const auto *transform = dynamic_cast<const TransformNode *>(child.get())) {
      childMatrix = matrix * transform->matrix;
    } else if (const auto *tint = dynamic_cast<const ColorNode *>(child.get())) {
      childHasColor = true;
      childColor = tint->color;
    }

    const auto part = std::dynamic_pointer_cast<PartNode>(child);
    if (part) {
      w.names->push_back(part->partName);
    }

    walk(child, childMatrix, childHasColor, childColor,
         unionPure && isUnionTransparent(*child), w);

    if (!part) {
      rebuilt.push_back(child);
      continue;
    }

    if (w.mode != PartRegistry::Mode::strip) {
      if (unionPure) {
        w.hoisted->push_back({part, matrix, hasColor, color});
        // Only a split takes the part out of the tree; an observer leaves the
        // tree exactly as a strip would and copies the part off to the side.
        if (w.mode == PartRegistry::Mode::split) continue;
      } else if (!w.warned) {
        w.warned = true;
        LOG(message_group::Warning, part->modinst->location(), "",
            "part(%1$s) is not separable: it is combined with its siblings by something "
            "other than a union, so %2$s",
            part->partName,
            w.mode == PartRegistry::Mode::split
              ? "its geometry stays with the untagged part of the model"
              : "it is not reported on its own");
      }
    }

    // Spliced in place rather than left as an empty group: a group would be a
    // union of its children, and adding one changes the order the booleans run
    // in and so the mesh that comes out. The whole point of the tag is that it
    // does not.
    rebuilt.insert(rebuilt.end(), part->children.begin(), part->children.end());
  }

  node->children = std::move(rebuilt);
}

/*
 * Puts a part's children back under the transform and colour it used to sit
 * inside, so the subtree stands on its own.
 *
 * The transforms are collapsed into one multmatrix because that is exactly
 * what nesting them means, and only the innermost colour is kept because that
 * is the one OpenSCAD would have painted the part with. Colours written inside
 * the part are untouched -- the subtree goes across whole.
 */
std::shared_ptr<AbstractNode> place(const Hoisted& item,
                                    std::vector<std::shared_ptr<AbstractNode>> children,
                                    std::vector<std::unique_ptr<ModuleInstantiation>>& synthetic)
{
  auto payload = std::make_shared<GroupNode>(item.node->modinst, "part");
  payload->children = std::move(children);

  std::shared_ptr<AbstractNode> wrapped = payload;
  if (item.hasColor) {
    synthetic.push_back(std::make_unique<ModuleInstantiation>("color"));
    auto tint = std::make_shared<ColorNode>(synthetic.back().get());
    tint->color = item.color;
    tint->children.push_back(wrapped);
    wrapped = tint;
  }
  if (!item.matrix.matrix().isIdentity()) {
    synthetic.push_back(std::make_unique<ModuleInstantiation>("multmatrix"));
    auto placed = std::make_shared<TransformNode>(synthetic.back().get(), "multmatrix");
    placed->matrix = item.matrix;
    placed->children.push_back(wrapped);
    wrapped = placed;
  }
  return wrapped;
}

/*
 * Assembles one standalone node per distinct name, sharing its subtrees with
 * the tree that is about to be rendered.
 *
 * Sharing is what makes measuring the parts nearly free: the geometry stage
 * caches by the id string of a subtree, so everything under a part has already
 * been answered for by the time the model itself has been rendered, and only
 * the union at the top of each part is new work.
 */
void buildObserved(const std::vector<Hoisted>& hoisted,
                   std::vector<PartRegistry::Observed>& observed,
                   std::vector<std::unique_ptr<ModuleInstantiation>>& synthetic)
{
  for (const auto& item : hoisted) {
    auto placed = place(item, item.node->children, synthetic);

    // Two tags with the same name are one part: a part is a thing you print,
    // not a call site.
    const auto same =
      std::find_if(observed.begin(), observed.end(), [&](const PartRegistry::Observed& seen) {
        return seen.name == item.node->partName;
      });
    if (same != observed.end()) {
      same->node->children.push_back(placed);
      continue;
    }
    synthetic.push_back(std::make_unique<ModuleInstantiation>("group"));
    auto object = std::make_shared<GroupNode>(synthetic.back().get(), "part");
    object->children.push_back(placed);
    observed.push_back({item.node->partName, object});
  }
}

}  // namespace

void PartRegistry::resolve(const std::shared_ptr<AbstractNode>& root)
{
  if (!root) {
    return;
  }

  std::vector<Hoisted> hoisted;
  Walk w{.mode = this->mode_, .names = &this->names_, .hoisted = &hoisted};
  walk(root, Transform3d::Identity(), false, Color4f{}, true, w);

  if (hoisted.empty()) {
    return;
  }

  if (this->mode_ == Mode::observe) {
    buildObserved(hoisted, this->observed_, this->synthetic_);
    return;
  }

  // Rebuild each hoisted part where the root can see it.
  std::vector<std::shared_ptr<AbstractNode>> objects;
  for (auto& item : hoisted) {
    auto wrapped = place(item, std::move(item.node->children), this->synthetic_);
    if (item.hasColor) {
      item.node->hasColor = true;
      item.node->color = item.color;
    }

    item.node->children.clear();
    item.node->children.push_back(wrapped);

    // Two tags with the same name are one object: a part is a thing you print,
    // not a call site.
    const auto same = std::find_if(objects.begin(), objects.end(), [&](const auto& object) {
      return std::static_pointer_cast<PartNode>(object)->partName == item.node->partName;
    });
    if (same == objects.end()) {
      objects.push_back(item.node);
    } else {
      auto& into = (*same)->children;
      into.insert(into.end(), item.node->children.begin(), item.node->children.end());
    }
  }

  // Whatever carried no tag is still geometry somebody asked for, so it
  // becomes an object of its own rather than being dropped on the floor.
  if (!root->children.empty()) {
    this->synthetic_.push_back(std::make_unique<ModuleInstantiation>("group"));
    auto rest = std::make_shared<PartNode>(this->synthetic_.back().get(), defaultName());
    rest->children = std::move(root->children);
    objects.push_back(rest);
  }

  root->children = std::move(objects);
  this->didSplit_ = true;
}

static std::shared_ptr<AbstractNode> builtin_part(const ModuleInstantiation *inst,
                                                  Arguments arguments, const Children& children)
{
  static const std::vector<Identifier> required{"name"};
  Parameters parameters = Parameters::parse(std::move(arguments), inst->location(), required);

  std::string name = parameters["name"].toString();
  if (parameters["name"].type() != Value::Type::STRING) {
    LOG(message_group::Warning, inst->location(), parameters.documentRoot(),
        "part() name should be a string, got %1$s", parameters["name"].toEchoStringNoThrow());
  }

  return children.instantiate(std::make_shared<PartNode>(inst, std::move(name)));
}

void register_builtin_part()
{
  Builtins::init("part", new BuiltinModule(builtin_part),
                 {
                   "part(name) { ... }",
                 });
}
