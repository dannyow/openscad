#pragma once

#include <memory>
#include <ostream>
#include <string>

class Geometry;

/*
 * The measurement channel: what the geometry backend already knows about the
 * solid it just built, reported instead of thrown away.
 *
 * The alternative it replaces is an export followed by a mesh library: write
 * the STL, load it in Python, ask trimesh for the volume, the bounding box,
 * the centre of mass, whether it is watertight. Every one of those numbers was
 * in hand a moment earlier -- Manifold computes volume, surface area, bounds,
 * genus and manifoldness as a matter of course -- and the round trip through a
 * file costs an export, a parse, and a second implementation of the same mesh
 * arithmetic that can quietly disagree with the first.
 *
 * The parts are the reason this is not just a bigger --summary. part() names
 * the pieces of an assembly; measuring the fused model answers questions about
 * a thing nobody prints. Per-part volume is what tells you how much filament
 * the black plate needs, and per-part manifoldness is what tells you which
 * plate is the broken one.
 */
void export_metrics(std::ostream& stream, const std::shared_ptr<const Geometry>& geom,
                    const std::string& documentPath);
