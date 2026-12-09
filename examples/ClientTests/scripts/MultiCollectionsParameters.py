# ==========================================================================
#  AIDA Detector description implementation
# --------------------------------------------------------------------------
# Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
# All rights reserved.
#
# For the licensing terms see $DD4hepINSTALL/LICENSE.
# For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
#
# ==========================================================================
"""

   Test of Geant4.setupDetector for a readout with multiple hits collections:
   - the parameters of the action apply to the collections without their own action type,
   - a collection with its own action type gets its own parameters (or none).

   python MultiCollectionsParameters.py [-compact <file>]

"""
import os
import sys
import DDG4


def run():
  kernel = DDG4.Kernel()
  geometry = "file:" + os.environ['DD4hepExamplesINSTALL'] + "/examples/ClientTests/compact/MultiCollections.xml"
  if '-compact' in sys.argv:
    geometry = sys.argv[sys.argv.index('-compact') + 1]
  kernel.loadGeometry(str(geometry))
  geant4 = DDG4.Geant4(kernel)
  seq, acts = geant4.setupDetector('TestCal', ('Geant4CalorimeterAction', {'HitCreationMode': 1}),
                                   collections=[('TestCallInnerLayerHits', 'Geant4CalorimeterAction',
                                                 {'HitCreationMode': 2}),
                                                ('TestCallMiddleLayerHits', 'Geant4CalorimeterAction'),
                                                'TestCallOuterLayerHits'])
  expected = {'TestCallInnerLayerHits': 2, 'TestCallMiddleLayerHits': 0, 'TestCallOuterLayerHits': 1}
  ok = len(acts) == len(expected)
  for act in acts:
    mode = int(act.HitCreationMode)
    want = expected.get(str(act.CollectionName))
    print('MultiCollectionsParameters: %-24s HitCreationMode %d (expected %s)' % (act.CollectionName, mode, want))
    ok = ok and mode == want
  print('MultiCollectionsParameters: %s' % ('PASSED' if ok else 'FAILED'))
  kernel.terminate()


if __name__ == "__main__":
  run()
