#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/ModuleInstantiation.h"
#include "core/node.h"
#include "geometry/linalg.h"

/*
 * Named parts of an assembly, carried out of one evaluation instead of
 * reconstructed from N of them.
 *
 * A multi-part model today is rendered once per part: the script branches on a
 * `-D part=` define and the caller invokes the binary again for every value it
 * knows about, paying full script evaluation and full geometry each time, and
 * then still has to know the list of names by reading the source. part(name)
 * says the same thing inside the model, so one evaluation yields every part,
 * named, and --parts list answers "what are they" without geometry at all.
 *
 * The tag has no geometric effect. In the ordinary case the nodes are taken
 * back out of the tree after instantiation and their children spliced into
 * their parent in place, so the tree handed to the CSG and geometry stages is
 * bit-for-bit the tree the same model builds without the tags -- which is what
 * lets a tagged model export the identical mesh. Only when a consumer asks for
 * the parts separately (Mode::split, for multi-object 3MF) is the tree
 * restructured, and then the restructuring is the point.
 */
class PartNode : public GroupNode
{
public:
  PartNode(const ModuleInstantiation *mi, std::string partName)
    : GroupNode(mi, "part"), partName(std::move(partName))
  {
  }
  std::string name() const override { return "part"; }

  std::string partName;

  // The colour of the innermost color() the part sits inside, if any. Recorded
  // when the part is hoisted, so the exporter can give the object a colour
  // without walking back up a tree that no longer has the same shape.
  bool hasColor = false;
  Color4f color;
};

/*
 * Collects the part names of one evaluation, and -- when asked -- splits the
 * tree along them.
 *
 * A singleton for the same reason the rest of the evaluator's side channels
 * are: SourceFile::instantiate is reached from the CLI, the GUI and the tests
 * without a shared object to hang this on. Cleared at the start of an
 * evaluation rather than the end of one, because the GUI keeps the previous
 * tree alive while it builds the next.
 */
class PartRegistry
{
public:
  enum class Mode {
    // Tags are recorded and then removed without a trace. The default, and
    // what every render that is not asking for the parts separately gets.
    strip,
    // Tags are recorded and each part is hoisted to the top of the tree as its
    // own object, so the geometry stage yields one geometry per part.
    split,
  };

  static PartRegistry& instance();

  void clear();
  void setMode(Mode mode) { mode_ = mode; }

  /*! The part names, in the order the tags appear in the tree. */
  [[nodiscard]] const std::vector<std::string>& names() const { return names_; }

  /*!
   * True once resolve() has actually split a tree: the geometry stage reads
   * this to know the root's children are separate objects rather than one
   * implicit union.
   */
  [[nodiscard]] bool didSplit() const { return didSplit_; }

  /*!
   * Records the part names and takes the part nodes out of the tree.
   *
   * Has to happen here, between instantiation and everything downstream, for
   * the same reason the metadata nodes do: a node that survived would have a
   * geometric effect, and an empty one inside an intersection empties the
   * intersection.
   */
  void resolve(const std::shared_ptr<AbstractNode>& root);

  /*! The name given to whatever geometry carries no tag. */
  static const char *defaultName() { return "default"; }

private:
  Mode mode_ = Mode::strip;
  bool didSplit_ = false;
  std::vector<std::string> names_;
  // Owns the instantiation the synthesised wrapper nodes point at. Nodes hold
  // a raw pointer to theirs and expect it to outlive them; the ones the parser
  // made are owned by the AST, and these have nowhere else to live.
  std::vector<std::unique_ptr<ModuleInstantiation>> synthetic_;
};

void register_builtin_part();
