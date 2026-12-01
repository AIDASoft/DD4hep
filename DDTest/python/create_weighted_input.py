#!/usr/bin/env python3
"""
Create a small EDM4hep input file with event weights different from 1.

Every event has one muon and an EventHeader, with the weight different from the first entry of the weights.
"""

import argparse
import sys

import edm4hep
from podio import Frame
from podio.root_io import Writer


def main():
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("output", help="EDM4hep file to create")
  args = parser.parse_args()

  writer = Writer(args.output)
  for n_event, weight in enumerate((0.5, 2.0, -1.5)):
    headers = edm4hep.EventHeaderCollection()
    header = headers.create()
    header.setEventNumber(n_event)
    header.setWeight(weight)
    for factor in (3.0, 4.0):
      header.addToWeights(factor * weight)

    particles = edm4hep.MCParticleCollection()
    particle = particles.create()
    particle.setPDG(13)
    particle.setGeneratorStatus(1)
    particle.setMass(0.10566)
    particle.setCharge(-1)
    particle.setMomentum(edm4hep.Vector3d(10.0, 0.0, 1.0))

    event = Frame()
    event.put(headers, "EventHeader")
    event.put(particles, "MCParticles")
    writer.write_frame(event, "events")
  return 0


if __name__ == "__main__":
  sys.exit(main())
