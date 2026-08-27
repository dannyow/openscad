#include "core/BuiltinContext.h"

#include <cmath>
#include <cstdint>

#include "core/AST.h"
#include "core/Builtins.h"
#include "core/Expression.h"
#include "core/callables.h"
#include "core/function.h"
#include "core/module.h"
#include "utils/printutils.h"

BuiltinContext::BuiltinContext(EvaluationSession *session) : Context(session)
{
  // The builtin table holds far more than 64 names, so a filter over it would
  // be saturated anyway. Accept every name.
  function_bits = ~uint64_t(0);
}

void BuiltinContext::init()
{
  for (const auto& assignment : Builtins::instance().getAssignments()) {
    this->set_variable(assignment->getName(), assignment->getExpr()->evaluate(shared_from_this()));
  }

  this->set_variable("PI", M_PI);
}

boost::optional<CallableFunction> BuiltinContext::lookup_local_function(const Identifier& name,
                                                                        const Location& loc) const
{
  const auto& functions = Builtins::instance().getFunctions();
  if (BuiltinFunction *const *search = functions.find(name)) {
    BuiltinFunction *f = *search;
    if (f->is_enabled()) {
      return CallableFunction{f};
    }

    LOG(message_group::Warning, loc, documentRoot(),
        "Experimental builtin function '%1$s' is not enabled", name);
  }
  return Context::lookup_local_function(name, loc);
}

boost::optional<InstantiableModule> BuiltinContext::lookup_local_module(const Identifier& name,
                                                                        const Location& loc) const
{
  const Builtins& builtins = Builtins::instance();
  const auto& modules = builtins.getModules();
  if (AbstractModule *const *search = modules.find(name)) {
    AbstractModule *m = *search;
    if (!m->is_enabled()) {
      LOG(message_group::Warning, loc, documentRoot(),
          "Experimental builtin module '%1$s' is not enabled", name);
    }
    const std::string& replacement = builtins.isDeprecated(name);
    if (!replacement.empty()) {
      LOG(message_group::Deprecated, loc, documentRoot(),
          "The %1$s() module will be removed in future releases. Use %2$s instead.", name, replacement);
    }
    if (m->is_enabled()) {
      return InstantiableModule{get_shared_ptr(), m};
    }
  }
  return Context::lookup_local_module(name, loc);
}
