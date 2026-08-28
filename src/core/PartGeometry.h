#pragma once

#include <memory>
#include <string>
#include <vector>

class Geometry;

/*
 * The geometry of each named part of the model that was just rendered.
 *
 * There are two shapes a run can leave the parts in, and a consumer that wants
 * to say something per part has to cope with both. A run that split the tree
 * (3MF) already has one geometry per part hanging off the root, each carrying
 * the tag it came from. A run that did not -- an STL export, where splitting
 * would change the file -- has the standalone copies PartRegistry::Mode
 * ::observe assembled beside the tree, and those still have to go through the
 * geometry stage. They share their subtrees with the model that was just
 * rendered, so nearly all of that is a cache lookup.
 *
 * Both --export-metrics and --export-clashes need exactly this, and they must
 * agree about it: a clash volume that came from a differently assembled copy
 * of a part than the volume reported beside it would be two answers about two
 * models. So it is asked once, here, rather than twice.
 */
struct PartGeometry {
  std::string name;
  std::shared_ptr<const Geometry> geom;
};

/*!
 * The parts of the model, in the order their tags appear. Empty when nothing
 * is tagged, and empty when the run never entered the geometry stage -- an
 * echo or a csg export, where measuring the parts would be the only geometry
 * in the run and nobody asked this command line for that.
 */
std::vector<PartGeometry> part_geometries(const std::shared_ptr<const Geometry>& geom,
                                          const std::string& documentPath);
