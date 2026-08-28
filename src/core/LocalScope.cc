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
 * True for the pure-OpenSCAD fallback definition of dim() that native-std.scad
 * carries.
 *
 * A model that wants the metadata channel has to keep rendering on a stock
 * binary, so it ships a fallback that echoes instead. A user module shadows a
 * builtin, so left alone that fallback would also shadow ours -- and including
 * the shim would silently switch the feature off. Recognising the definition
 * and letting the builtin stand is the whole of the guarded dispatch: same
 * source, same result, better channel.
 *
 * Matched on the defining FILE as well as the full parameter list. The
 * signature alone is a weak guard: it decides what somebody else's module
 * means from its shape, and a module that matches by accident would be stood
 * aside for and its body never run -- a silent wrong answer, which is the
 * failure mode this whole channel exists to remove. location() is populated at
 * addModule time and names the included file, so the shim is recognised and
 * nothing else is.
 */
bool isFallbackDim(const UserModule& module)
{
  static const std::vector<std::string> signature{"label", "value", "from", "to", "units"};
  if (module.name != "dim" || module.parameters.size() != signature.size()) {
    return false;
  }
  if (module.location().filePath().filename() != "native-std.scad") {
    return false;
  }
  for (size_t i = 0; i < signature.size(); ++i) {
    if (module.parameters[i]->getName() != signature[i]) {
      return false;
    }
  }
  return true;
}

}  // namespace

void LocalScope::addModule(const std::shared_ptr<class UserModule>& module)
{
  assert(module);
  if (isFallbackDim(*module)) {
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
