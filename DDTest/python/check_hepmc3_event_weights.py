#!/usr/bin/env python3
"""
Check the event weights of an EDM4hep simulation output from a HepMC3 input with several weights.

All weights have to be in EventHeader.weights, EventHeader.weight has to be the first of them, and the
weight names have to be in the file metadata.
"""

import argparse
import sys

from podio.reading import get_reader


def main():
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("output", help="EDM4hep output file of the simulation")
  parser.add_argument("names", nargs="+", help="expected names of the event weights")
  args = parser.parse_args()

  reader = get_reader(args.output)

  metadata = reader.get("metadata")[0]
  if "EventWeightNames" not in metadata.parameters:
    print("ERROR: no EventWeightNames in the metadata")
    return 1
  names = metadata.get_parameter("EventWeightNames")
  names = [name.decode() if isinstance(name, bytes) else name for name in names]
  if names != args.names:
    print(f"ERROR: EventWeightNames in the metadata {names}, expected {args.names}")
    return 1

  n_events = 0
  for event in reader.get("events"):
    header = event.get("EventHeader")[0]
    weights = list(header.getWeights())
    if len(weights) != len(args.names):
      print(f"ERROR: event {n_events}: {len(weights)} weights, expected {len(args.names)}")
      return 1
    if header.getWeight() != weights[0]:
      print(f"ERROR: event {n_events}: weight {header.getWeight()} != weights[0] {weights[0]}")
      return 1
    n_events += 1

  if n_events == 0:
    print("ERROR: no events found in the output")
    return 1

  print(f"Event weights of {n_events} events and their {len(names)} names found")
  return 0


if __name__ == "__main__":
  sys.exit(main())
