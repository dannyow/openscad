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
 *
 * The answer is a `relation`, because a number alone was ambiguous. Three
 * situations a printer behaves differently in:
 *
 *   overlap   the parts interpenetrate. A print-in-place mechanism with an
 *             overlap in it comes off the bed as one fused lump.
 *   contact   their surfaces meet and share no volume. They will fuse too --
 *             but by touching, and the fix is a clearance rather than a move.
 *   clear     neither. There is space between them, and how much is the
 *             design tolerance the mechanism runs on.
 *
 * The word matters more than the number: it is the vocabulary a person and a
 * tool have to share to talk about the same model. "These two touch" has to
 * come back as contact, not as "0 mm3 of overlap, so false".
 *
 * Per pair:
 *
 *   { "a": name, "b": name, "relation": "overlap" | "contact" | "clear",
 *     "overlap_mm3": number,          always, as measured, never clamped
 *     "contact_area_mm2": number,     when relation is contact
 *     "gap_mm": number }              when relation is clear
 */
void export_clashes(std::ostream& stream, const std::shared_ptr<const Geometry>& geom,
                    const std::string& documentPath);
