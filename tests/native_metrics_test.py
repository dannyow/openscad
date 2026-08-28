#!/usr/bin/env python3

# --export-metrics regression driver
#
# Usage: <script> <inputfile> --openscad=<executable-path> [--mesh=<suffix>]
#                 [<openscad args>] <outfile>
#
# Runs OpenSCAD with --export-metrics and writes the resulting document to
# <outfile> for the framework's JSON comparison.
#
# It exists because the document is made of measurements, and a measurement is
# not something a golden file can hold to the last bit: a volume comes out of a
# long chain of floating point, and the digit it ends on is a property of the
# compiler and the CPU as much as of the model. So the numbers are rounded here
# -- to four decimals, which is far finer than any of these models is
# interesting to and far coarser than the noise -- and anything within a
# nanometre of zero is snapped to zero, because a centroid on an axis of
# symmetry comes out as a few times 1e-18 with whichever sign the summation
# order happened to give it.
#
# --mesh says what to write the model itself out as. The point of the 3mf run
# is that it is the one export that splits the tree along the part() tags: it
# measures the parts from geometry the run already produced one-per-part, where
# every other format measures copies assembled beside the tree. Two routes to
# the same numbers, pinned to one golden.

import argparse
import json
import os
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument("--openscad", required=True, help="Specify OpenSCAD executable.")
parser.add_argument("--mesh", default="stl", help="Suffix of the mesh export to write alongside.")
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
# --export-metrics reports on what was exported, so there has to be an export.
meshfile = outfile + "." + args.mesh

export_cmd = [args.openscad, inputfile, "--export-metrics", "-", "-o", meshfile] + passthrough

print("Running OpenSCAD:", file=sys.stderr)
print(" ".join(export_cmd), file=sys.stderr)
sys.stderr.flush()

proc = subprocess.run(export_cmd, stdout=subprocess.PIPE, stderr=None)

if os.path.exists(meshfile):
    os.unlink(meshfile)

if proc.returncode != 0:
    failquit("openscad failed with return code %d" % proc.returncode)

documents = [line for line in proc.stdout.decode("utf-8").splitlines() if line.strip()]
if len(documents) != 1:
    failquit("expected one metrics document on stdout, got %d" % len(documents))

try:
    metrics = json.loads(documents[0])
except ValueError as err:
    failquit("could not parse metrics document: " + repr(err) + "\n" + documents[0])


def settle(value):
    if isinstance(value, bool) or not isinstance(value, float):
        if isinstance(value, dict):
            return {key: settle(item) for key, item in value.items()}
        if isinstance(value, list):
            return [settle(item) for item in value]
        return value
    if abs(value) < 1e-9:
        return 0.0
    return round(value, 4)


with open(outfile, "w") as stream:
    json.dump(settle(metrics), stream, indent=2, sort_keys=True)
    stream.write("\n")
