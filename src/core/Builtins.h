#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "core/Assignment.h"
#include "core/Identifier.h"

class AbstractModule;
class BuiltinFunction;

void initialize_rng();

class Builtins
{
public:
  Builtins(const Builtins&) = delete;
  Builtins& operator=(const Builtins&) = delete;
  Builtins(Builtins&&) = delete;
  Builtins& operator=(Builtins&&) = delete;

  static Builtins& instance();

  static void init(const std::string& name, AbstractModule *module);
  static void init(const std::string& name, AbstractModule *module,
                   const std::vector<std::string>& calltipList);
  static void init(const std::string& name, BuiltinFunction *function,
                   const std::vector<std::string>& calltipList);
  static void initialize();
  const std::string& isDeprecated(const Identifier& name) const;

  const auto& getAssignments() const { return assignments; }
  const auto& getFunctions() const { return functions; }
  const auto& getModules() const { return modules; }

  static std::unordered_map<std::string, std::vector<std::string>> keywordList;

private:
  Builtins();
  ~Builtins() = default;

  static void initKeywordList();

  AssignmentList assignments;
  // Keyed by Identifier: these are probed for every builtin call in a script,
  // and a pointer compare beats hashing the name each time.
  std::unordered_map<Identifier, BuiltinFunction *> functions;
  std::unordered_map<Identifier, AbstractModule *> modules;

  std::unordered_map<Identifier, std::string> deprecations;
};
