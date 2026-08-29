#include "core/NativeFallbacks.h"

#include <algorithm>
#include <string>
#include <vector>

#include "core/Builtins.h"
#include "core/Identifier.h"
#include "utils/printutils.h"

NativeFallbacks& NativeFallbacks::instance()
{
  static NativeFallbacks instance;
  return instance;
}

void NativeFallbacks::clear()
{
  shadow_records.clear();
  waived_names.clear();
}

void NativeFallbacks::recordShadow(const std::string& name, const Location& loc)
{
  /*
   * First definition wins the report. A name defined twice is already the
   * subject of the parser's own reassignment warning, and repeating it here
   * would say the same thing in a second voice.
   */
  if (findShadow(name)) {
    return;
  }
  shadow_records.push_back(Shadow{name, loc});
}

void NativeFallbacks::recordWaived(const std::string& name)
{
  if (std::find(waived_names.begin(), waived_names.end(), name) == waived_names.end()) {
    waived_names.push_back(name);
  }
}

const NativeFallbacks::Shadow *NativeFallbacks::findShadow(const std::string& name) const
{
  for (const auto& shadow : shadow_records) {
    if (shadow.name == name) {
      return &shadow;
    }
  }
  return nullptr;
}

bool NativeFallbacks::channelActive(const std::string& name) const
{
  if (!Builtins::instance().getModules().find(Identifier(name))) {
    return false;
  }
  return findShadow(name) == nullptr;
}

bool NativeFallbacks::warnIfShadowed(const std::string& name, const std::string& flag,
                                     const std::string& documentRoot) const
{
  const Shadow *shadow = findShadow(name);
  if (!shadow) {
    return false;
  }
  LOG(message_group::Warning, shadow->loc, documentRoot,
      "%1$s was requested, but %2$s() is defined as a user module here and shadows the native "
      "implementation, so no %2$s() calls were recorded. If that definition is a portability "
      "fallback, declare it with __native_fallbacks__ = [\"%2$s\"];",
      flag, name);
  return true;
}
