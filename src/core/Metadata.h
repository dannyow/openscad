#pragma once

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "core/node.h"
#include "geometry/linalg.h"

class RenderStatistic;

/*
 * The structured metadata channel: what the model knows about itself, carried
 * out of the evaluator instead of scraped back out of stderr.
 *
 * The `echo("dim: ...")` convention this replaces has two costs its users pay
 * every time. It is text, so the reader needs a regex and the writer needs to
 * agree with it; and the anchor points in it are hand-typed numbers, which the
 * author has to keep in the exported mesh's coordinate system by hand -- they
 * go stale the moment a transform above them moves. Both are recorded here
 * instead: the values are structured, and the anchors are resolved from where
 * the call actually sits in the node tree.
 *
 * The echo convention keeps working; nothing here removes or intercepts it.
 */
struct DimRecord {
  std::string label;
  double value = 0.0;
  // False when dim() was handed something that is not a number. The record is
  // still emitted -- the label and the source line are how the author finds
  // it -- but the value goes out as JSON null, because a 0.0 that reads like a
  // real measurement is worse than an obvious hole. Same reasoning as
  // hasAnchors below.
  bool hasValue = true;
  // Empty when the call left units unstated; not defaulted, because guessing
  // millimetres would be indistinguishable from the author having said so.
  std::string units;
  bool hasAnchors = false;
  Vector3d from{0, 0, 0};
  Vector3d to{0, 0, 0};
  // Relative to the document root, so a record identifies its call site the
  // same way a warning does.
  std::string file;
  int line = 0;
};

/*
 * Collects the records of one evaluation.
 *
 * Lifetime: a record is addressed by index from a node in the tree, so the
 * registry must be cleared at the start of an evaluation rather than the end
 * of one -- the GUI keeps the previous tree alive while it builds the next.
 */
class MetadataRegistry
{
public:
  static MetadataRegistry& instance();

  void clear();
  [[nodiscard]] bool empty() const { return records_.empty(); }
  [[nodiscard]] const std::vector<DimRecord>& records() const { return records_; }

  /*! Stores a record, returning the index its tree node refers back to. */
  size_t add(DimRecord record);

  /*!
   * Rewrites each record's anchors into root coordinates and takes the dim
   * nodes back out of the tree.
   *
   * Both halves have to happen here. The anchors are only knowable with the
   * transforms above the call in hand, which is a property of the tree and not
   * of the context the call was evaluated in; and the nodes have to go before
   * anything downstream sees them, because an empty node left inside an
   * intersection would change the model's meaning.
   */
  void resolve(const std::shared_ptr<AbstractNode>& root);

private:
  std::vector<DimRecord> records_;
};

/*!
 * A dim() call's placeholder in the node tree.
 *
 * It carries no geometry and does not survive @ref MetadataRegistry::resolve,
 * which runs before the tree reaches the CSG or geometry stages. Deliberately
 * not VISITABLE: it dispatches as the GroupNode it is, so a visitor that did
 * somehow meet one would see an empty group rather than abort.
 */
class DimNode : public GroupNode
{
public:
  DimNode(const ModuleInstantiation *mi, size_t record) : GroupNode(mi, "dim"), record(record) {}
  std::string name() const override { return "dim"; }

  const size_t record;
};

/*!
 * Writes the evaluation's records, and the phase times measured alongside
 * them, as the --export-meta document.
 */
void export_meta(std::ostream& stream, const RenderStatistic& statistic);

void register_builtin_metadata();
