#pragma once

#include <string>
#include <vector>

#include "core/AST.h"

/*
 * A model that calls a native extension has to keep rendering on a stock
 * OpenSCAD, so it includes a file defining the same names in plain OpenSCAD.
 * But a user module shadows a builtin, so left alone that fallback would also
 * shadow ours, and including the shim would quietly switch the feature off.
 *
 * The shim therefore declares what it is doing:
 *
 *   __native_fallbacks__ = ["dim", "part"];
 *
 * Every name in that list which this binary implements natively is left
 * unbound, so calls reach the builtin. Names it does not implement bind
 * normally, which is what lets a shim written for a later binary keep working
 * on an earlier one.
 *
 * The declaration is a waiver, not a reservation. It speaks only for the
 * definitions in its own scope, so a part() of somebody's own keeps its body
 * and runs it -- the extensions must never change what a model means.
 *
 * What is recorded here is the other half: when a user module shadows a native
 * name WITHOUT declaring itself a fallback, that is legal and silent, right up
 * until someone asks for the channel it displaced. Then it is a contradiction
 * between the request and the source, and saying so is the whole point --
 * an empty metadata file and a zero exit code is the failure this channel
 * exists to remove.
 */
class NativeFallbacks
{
public:
  struct Shadow
  {
    std::string name;
    Location loc;
  };

  NativeFallbacks(const NativeFallbacks&) = delete;
  NativeFallbacks& operator=(const NativeFallbacks&) = delete;

  static NativeFallbacks& instance();

  /* Cleared when the outermost parse begins, so a re-parse in the GUI does not
   * answer with what the previous source said. */
  void clear();

  void recordShadow(const std::string& name, const Location& loc);
  void recordWaived(const std::string& name);

  /* Null unless a user module of that name is bound over the builtin. */
  const Shadow *findShadow(const std::string& name) const;

  /* True when calls to this name reach the builtin: it is implemented here and
   * nothing is bound over it. */
  bool channelActive(const std::string& name) const;

  const std::vector<Shadow>& shadows() const { return shadow_records; }
  const std::vector<std::string>& waived() const { return waived_names; }

  /*
   * Warn that a requested channel cannot fire because its name is taken.
   * `flag` names the option the caller passed, so the message points at the
   * contradiction rather than at the mechanism. No-op when the channel is
   * active. Returns true when it warned.
   */
  bool warnIfShadowed(const std::string& name, const std::string& flag,
                      const std::string& documentRoot) const;

private:
  NativeFallbacks() = default;

  std::vector<Shadow> shadow_records;
  std::vector<std::string> waived_names;
};
