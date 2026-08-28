#!/usr/bin/env python3

# --export-meta regression driver
#
# Usage: <script> <inputfile> --openscad=<executable-path> [--twice]
#                 [<openscad args>] <outfile>
#
# Runs OpenSCAD with --export-meta and writes the resulting document to
# <outfile> for the framework's JSON comparison.
#
# It exists because the document carries per-phase timings, and a wall clock is
# not something a golden file can hold: on a loaded machine a phase that
# normally rounds to 0 ms rounds to 1 or 2 instead, and the test would fail for
# reasons that have nothing to do with the model. So the timings are checked
# for shape here -- every phase key present must carry a non-negative integer
# -- and then replaced by a placeholder, which leaves the golden pinning the
# set of phase keys and the whole of the dims array.
#
# With --twice the model is exported twice in one process and the second run's
# document is the one compared. Nothing about a model changes between two
# evaluations of it, so the answer must be the same one -- which is what makes
# this the check on the registry being cleared between runs rather than
# accumulating the records of every run before it.

import argparse
import json
import os
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument("--openscad", required=True, help="Specify OpenSCAD executable.")
parser.add_argument("--twice", action="store_true",
                    help="Export twice in one process and compare the second run.")
args, remaining_args = parser.parse_known_args()

inputfile = remaining_args[0]
outfile = remaining_args[-1]
passthrough = remaining_args[1:-1]  # Passed on to the OpenSCAD executable


def failquit(message):
    print(message, file=sys.stderr)
    sys.exit(1)


if not os.path.exists(inputfile):
    failquit("can't find input file named: " + inputfile)
if not os.path.exists(args.openscad):
    failquit("can't find openscad executable named: " + args.openscad)

# The exported mesh is not what this test is about; it is written only because
# --export-meta reports what an export cost, so there has to be one.
meshfiles = [outfile + ".1.stl"]
if args.twice:
    meshfiles.append(outfile + ".2.stl")

export_cmd = [args.openscad, inputfile, "--export-meta", "-"]
for meshfile in meshfiles:
    export_cmd += ["-o", meshfile]
export_cmd += passthrough

print("Running OpenSCAD:", file=sys.stderr)
print(" ".join(export_cmd), file=sys.stderr)
sys.stderr.flush()

proc = subprocess.run(export_cmd, stdout=subprocess.PIPE, stderr=None)

for meshfile in meshfiles:
    if os.path.exists(meshfile):
        os.unlink(meshfile)

if proc.returncode != 0:
    failquit("openscad failed with return code %d" % proc.returncode)

# One document per export, each written as a single line. The last one is the
# run being compared.
documents = [line for line in proc.stdout.decode("utf-8").splitlines() if line.strip()]
if len(documents) != len(meshfiles):
    failquit("expected %d metadata documents on stdout, got %d" %
             (len(meshfiles), len(documents)))

try:
    meta = json.loads(documents[-1])
except ValueError as err:
    failquit("could not parse metadata document: " + repr(err) + "\n" + documents[-1])

phases = meta.get("phases")
if not isinstance(phases, dict):
    failquit("metadata document has no phases object")
for name, value in phases.items():
    if not isinstance(value, int) or isinstance(value, bool) or value < 0:
        failquit("phase '%s' is not a non-negative integer: %r" % (name, value))
    phases[name] = "<ms>"

with open(outfile, "w") as stream:
    json.dump(meta, stream, indent=2, sort_keys=True)
    stream.write("\n")
