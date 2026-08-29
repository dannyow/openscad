#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "core/Assignment.h"
#include "core/Identifier.h"
#include "core/IdentifierMap.h"

class AbstractNode;
class Context;

class LocalScope
{
public:
  size_t numElements() const { return assignments.size() + moduleInstantiations.size(); }
  void print(std::ostream& stream, const std::string& indent, const bool inlined = false) const;
  std::shared_ptr<AbstractNode> instantiateModules(const std::shared_ptr<const Context>& context,
                                                   const std::shared_ptr<AbstractNode>& target) const;
  std::shared_ptr<AbstractNode> instantiateModules(const std::shared_ptr<const Context>& context,
                                                   const std::shared_ptr<AbstractNode>& target,
                                                   const std::vector<size_t>& indices) const;
  void addModuleInst(const std::shared_ptr<class ModuleInstantiation>& modinst);
  void addModule(const std::shared_ptr<class UserModule>& module);
  void addFunction(const std::shared_ptr<class UserFunction>& function);
  void addAssignment(const std::shared_ptr<class Assignment>& assignment);
  bool hasChildren() const { return !(moduleInstantiations.empty()); }

  /**
   * @brief Settle which definitions here stand aside for a builtin
   *
   * A model that calls a native extension ships a plain-OpenSCAD definition of
   * the same name so it still renders on a stock binary, and declares what it
   * has done with `__native_fallbacks__ = ["dim", "part"];`. Every declared
   * name this binary implements natively is left unbound, so calls reach the
   * builtin; everything else keeps its body and runs it.
   *
   * Runs once the scope is complete, because the declaration may be parsed
   * after the definitions it speaks for. Called on a file's own scope, so a
   * declaration is read where it was written and cannot reach into a caller.
   */
  void resolveNativeFallbacks();

  /**
   * @brief Search corresponding environment of name for type
   *
   * FYI can only find `function x()` not `x = function ()`
   */
  template <typename T>
  std::optional<T> lookup(const Identifier& name) const;

  /**
   * @brief Union of Identifier::bit() over the functions defined here
   *
   * Lets a context frame reject a function lookup without probing the table.
   * See ContextFrame::may_hold_function().
   */
  uint64_t functionBits() const { return function_bits; }

  AssignmentList assignments;
  std::vector<std::shared_ptr<ModuleInstantiation>> moduleInstantiations;

  inline const IdentifierMap<std::shared_ptr<UserFunction>>& getUserFunctions() const
  {
    return functions;
  }

  inline const IdentifierMap<std::shared_ptr<UserModule>>& getUserModules() const
  {
    return modules;
  }

private:
  // Modules and functions are stored twice; once for lookup and once for AST serialization
  // FIXME: Should we split this class into an ASTNode and a run-time support class?
  IdentifierMap<std::shared_ptr<UserFunction>> functions;
  IdentifierMap<std::shared_ptr<UserModule>> modules;
  uint64_t function_bits{0};

  // All below only used for printing:
  std::vector<std::pair<std::string, std::shared_ptr<UserModule>>> astModules;
  std::vector<std::pair<std::string, std::shared_ptr<UserFunction>>> astFunctions;
};

template <>
std::optional<UserFunction *> LocalScope::lookup(const Identifier& name) const;

template <>
std::optional<UserModule *> LocalScope::lookup(const Identifier& name) const;
