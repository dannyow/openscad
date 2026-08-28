#include "core/LocalScope.h"

#include <cassert>
#include <cstddef>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "core/Assignment.h"
#include "core/ModuleInstantiation.h"
#include "core/UserModule.h"
#include "core/function.h"
#include "core/node.h"

void LocalScope::addModuleInst(const std::shared_ptr<ModuleInstantiation>& modinst)
{
  assert(modinst);
  this->moduleInstantiations.push_back(modinst);
}

namespace {

/*
 * True for the pure-OpenSCAD fallback definition of part() that
 * native-std.scad carries.
 *
 * A model that tags its parts still has to render on a stock binary, so it
 * ships a definition that just passes its children through. But a user module
 * shadows a builtin, so left alone that fallback would also shadow ours -- and
 * including the shim would silently switch the tagging off, which is the worst
 * of both. Recognising the definition and letting the builtin stand is the
 * whole of the guarded dispatch.
 *
 * The body cannot be part of the match: the parser registers a module before it
 * reads its body, so there is nothing to look at yet. The file it was defined
 * in is known, though, and that is the sharper question anyway -- not "does
 * this look like the shim" but "is this the shim". So the substitution is
 * gated on the definition coming out of native-std.scad, and a part(name) of
 * somebody's own keeps its body and runs it.
 *
 * Matched on the basename, because the shim is found wherever the library path
 * or the model's own directory puts it, and on the signature too, so a future
 * native-std.scad can carry an unrelated part() without this silently
 * swallowing it. The check runs once per definition rather than once per call.
 */
bool isFallbackPart(const UserModule& module)
{
  return module.name == "part" && module.parameters.size() == 1 &&
         module.parameters[0]->getName() == "name" &&
         module.location().filePath().filename() == "native-std.scad";
}

}  // namespace

void LocalScope::addModule(const std::shared_ptr<class UserModule>& module)
{
  assert(module);
  if (isFallbackPart(*module)) {
    // Still recorded for AST serialization: the definition is really there in
    // the source, and --export-format ast should say so.
    this->astModules.emplace_back(module->name, module);
    return;
  }
  this->modules.insert_or_assign(Identifier(module->name), module);
  this->astModules.emplace_back(module->name, module);
}

void LocalScope::addFunction(const std::shared_ptr<class UserFunction>& func)
{
  assert(func);
  const Identifier name(func->name);
  this->functions.insert_or_assign(name, func);
  this->function_bits |= name.bit();
  this->astFunctions.emplace_back(func->name, func);
}

void LocalScope::addAssignment(const std::shared_ptr<Assignment>& assignment)
{
  this->assignments.push_back(assignment);
}

template <>
std::optional<UserFunction *> LocalScope::lookup(const Identifier& name) const
{
  if (const auto *search = this->functions.find(name)) {
    return search->get();
  }
  return {};
}

template <>
std::optional<UserModule *> LocalScope::lookup(const Identifier& name) const
{
  if (const auto *search = this->modules.find(name)) {
    return search->get();
  }
  return {};
}

void LocalScope::print(std::ostream& stream, const std::string& indent, const bool inlined) const
{
  for (const auto& f : this->astFunctions) {
    f.second->print(stream, indent);
  }
  for (const auto& m : this->astModules) {
    m.second->print(stream, indent);
  }
  for (const auto& assignment : this->assignments) {
    assignment->print(stream, indent);
  }
  for (const auto& inst : this->moduleInstantiations) {
    inst->print(stream, indent, inlined);
  }
}

std::shared_ptr<AbstractNode> LocalScope::instantiateModules(
  const std::shared_ptr<const Context>& context, const std::shared_ptr<AbstractNode>& target) const
{
  for (const auto& modinst : this->moduleInstantiations) {
    const auto node = modinst->evaluate(context);
    if (node) {
      target->children.push_back(node);
    }
  }
  return target;
}

std::shared_ptr<AbstractNode> LocalScope::instantiateModules(
  const std::shared_ptr<const Context>& context, const std::shared_ptr<AbstractNode>& target,
  const std::vector<size_t>& indices) const
{
  for (size_t index : indices) {
    assert(index < this->moduleInstantiations.size());
    const auto node = moduleInstantiations[index]->evaluate(context);
    if (node) {
      target->children.push_back(node);
    }
  }
  return target;
}
