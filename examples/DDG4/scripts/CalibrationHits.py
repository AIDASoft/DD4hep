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
#
"""

   dd4hep example setup using the python configuration

   Test of the calorimeter calibration hits (Geant4CalibrationCalorimeterAction)

   python CalibrationHits.py -compact <file> -detector <name> [-events <n>] [-particle <name>]
                             [-min_fraction <f>] [-passive <regex>] [-batch]

"""


def run():
  import DDG4
  from DDG4 import OutputLevel as Output
  from g4units import GeV, MeV

  args = DDG4.CommandLine()
  kernel = DDG4.Kernel()
  kernel.loadGeometry(str(args.compact))
  geant4 = DDG4.Geant4(kernel)
  geant4.printDetectors()
  geant4.setupCshUI()
  if args.batch:
    kernel.UI = ''

  rndm = DDG4.Action(kernel, 'Geant4Random/Random')
  rndm.Seed = 987654321
  rndm.initialize()

  geant4.setupGun("Gun", particle=args.particle or 'pi-', energy=10 * GeV, multiplicity=1)
  part = DDG4.GeneratorAction(kernel, "Geant4ParticleHandler/ParticleHandler")
  kernel.generatorAction().adopt(part)
  part.MinimalKineticEnergy = 1 * MeV

  seq, acts = geant4.setupCalorimeter(args.detector, type='Geant4CalibrationCalorimeterAction')
  if not isinstance(acts, list):
    acts = [acts]
  for act in acts:
    # Write the prompt hits and keep the step contributions to check them
    act.IncludePrompt = True
    act.CalibContributions = 'step'
    act.PassiveVolumes = args.passive or ''
  readout = geant4.description.sensitiveDetector(str(args.detector)).readout().name()
  check = DDG4.SteppingAction(kernel, 'CalibrationHitsCheck/CalibrationHitsCheck')
  check.Detector = args.detector
  check.Collections = [str(a.CollectionName) or readout for a in acts]
  check.CheckPrompt = True
  check.MinEnvelopeFraction = float(args.min_fraction or -1)
  kernel.steppingAction().adopt(check)

  balance = DDG4.SteppingAction(kernel, 'Geant4EnergyBalanceAction/EnergyBalance')
  kernel.steppingAction().adopt(balance)
  kernel.setOutputLevel('CalibrationHitsCheck', Output.INFO)

  phys = kernel.physicsList()
  phys.extends = 'QGSP_BERT'
  phys.enableUI()
  geant4.execute(num_events=int(args.events or 5))


if __name__ == "__main__":
  run()
