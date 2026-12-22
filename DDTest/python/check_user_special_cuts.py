#!/usr/bin/env python3
"""
Check that the primary particles of an EDM4hep simulation output end where the time_max user limit kills them.

Meant for the output of DDTest/inputFiles/UserSpecialCuts.xml with a particle gun at the origin: with
time_max = 2 ns the primary particles (beta = 1) have to end about 60 cm from the origin, inside the box
of 2 m with the limit. Without the G4UserSpecialCuts process they would leave the world volume at 5 m.
"""

import argparse
import math
import sys

from podio.reading import get_reader


def main():
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("output", help="EDM4hep output file of the simulation")
  parser.add_argument("--time-max", type=float, default=2.0, help="time_max of the user limit in ns")
  parser.add_argument("--min-beta", type=float, default=0.9, help="minimum beta of the primary particles")
  args = parser.parse_args()

  c_light = 299.792458  # mm/ns
  max_distance = c_light * args.time_max * 1.001
  min_distance = c_light * args.time_max * args.min_beta

  n_primaries = 0
  for i_event, event in enumerate(get_reader(args.output).get("events")):
    for particle in event.get("MCParticles"):
      if particle.getGeneratorStatus() != 1:
        continue
      vertex, endpoint = particle.getVertex(), particle.getEndpoint()
      distance = math.sqrt(sum((getattr(endpoint, c) - getattr(vertex, c))**2 for c in "xyz"))
      print(f"event {i_event}: primary PDG {particle.getPDG()} ends at {distance:.1f} mm from its vertex")
      if not min_distance <= distance <= max_distance:
        print(f"TEST_FAILED: expected a distance between {min_distance:.1f} mm and {max_distance:.1f} mm"
              f" for time_max = {args.time_max} ns")
        return 1
      n_primaries += 1

  if n_primaries == 0:
    print("TEST_FAILED: no primary particles found in the output")
    return 1

  print(f"TEST_PASSED: all {n_primaries} primary particles were stopped by time_max = {args.time_max} ns")
  return 0


if __name__ == "__main__":
  sys.exit(main())
