#pragma once

#include <memory>
#include <ostream>
#include <string>

class Geometry;

/*
 * The interference channel: does any named part of this assembly occupy space
 * another one already occupies?
 *
 * It is the question a print-in-place mechanism is verified by, and the way it
 * is asked today is a shell script. The model grows a `-D part=clash` branch
 * whose whole body is an intersection() of two subassemblies; the caller
 * invokes the binary once per pose, exports an STL, and reads the answer off
 * whether the file exists -- OpenSCAD writes no file for an empty result -- or
 * loads both meshes in Python and intersects them again with trimesh. Either
 * way the model has to carry a branch that exists only to be measured, every
 * pose pays a full evaluation, and the answer comes back as a triangle count
 * rather than as a volume.
 *
 * part() already names the pieces. Every unordered pair of them is a question
 * with a number for an answer, and the backend that just rendered the model
 * can answer all of them out of the geometry cache it already filled.
 */
void export_clashes(std::ostream& stream, const std::shared_ptr<const Geometry>& geom,
                    const std::string& documentPath);
