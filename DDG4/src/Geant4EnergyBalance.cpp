//==========================================================================
//  AIDA Detector description implementation
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : M.LeBlanc
//
//==========================================================================

// Framework include files
#include <DDG4/Geant4EnergyBalance.h>

// Geant4 include files
#include <CLHEP/Units/SystemOfUnits.h>
#include <G4EmProcessSubType.hh>
#include <G4Electron.hh>
#include <G4Neutron.hh>
#include <G4ParticleDefinition.hh>
#include <G4Proton.hh>
#include <G4Step.hh>
#include <G4Track.hh>
#include <G4VProcess.hh>

// C/C++ include files
#include <cmath>
#include <cstdlib>

using namespace dd4hep::sim;

namespace {
  /// PDG codes of the neutrinos
  inline bool isNeutrino(int pdg)  {
    const int apdg = std::abs(pdg);
    return apdg == 12 || apdg == 14 || apdg == 16;
  }
}

/// Measurable energy of a particle with the given kinetic energy
double Geant4EnergyBalance::measurableEnergy(const G4ParticleDefinition* definition, double kinetic_energy)  {
  const int    pdg  = definition->GetPDGEncoding();
  const double etot = kinetic_energy + definition->GetPDGMass();
  if ( isNeutrino(pdg) ) return 0e0;
  if ( pdg > 1000010019 ) return kinetic_energy;           // nuclei (deuteron and heavier)
  switch ( pdg )  {
  case    11: return etot - G4Electron::Definition()->GetPDGMass();
  case   -11: return etot + G4Electron::Definition()->GetPDGMass();
  case  2212: return etot - G4Proton::Definition()->GetPDGMass();
  case  2112: return etot - G4Neutron::Definition()->GetPDGMass();
  case -2112: return etot + G4Neutron::Definition()->GetPDGMass();
  case  3112: return etot - G4Neutron::Definition()->GetPDGMass();  // Sigma-
  case -3112: return etot + G4Neutron::Definition()->GetPDGMass();  // anti-Sigma-
  default:    break;
  }
  const double baryon_number = definition->GetBaryonNumber();
  if ( baryon_number > 0 ) return etot - G4Proton::Definition()->GetPDGMass();
  if ( baryon_number < 0 ) return etot + G4Proton::Definition()->GetPDGMass();
  return etot;
}

/// Split the energy lost in one step into its categories
Geant4EnergyBalance::Energies Geant4EnergyBalance::classify(const G4Step* step)  {
  Energies e;
  const G4Track*              track = step->GetTrack();
  const G4ParticleDefinition* def   = track->GetDefinition();
  const int                   pdg   = def->GetPDGEncoding();
  // Neutrinos were accounted for when they were produced
  if ( isNeutrino(pdg) ) return e;

  e.visible = step->GetTotalEnergyDeposit();
  const G4StepPoint* post    = step->GetPostStepPoint();
  const G4VProcess*  process = post->GetProcessDefinedStep();
  if ( pdg == 11 || pdg == -11 || (process && process->GetProcessSubType() == fPhotoElectricEffect) )
    e.em = e.visible;

  const double ekin_pre   = step->GetPreStepPoint()->GetKineticEnergy();
  const double ekin_post  = post->GetKineticEnergy();
  const bool   leaves     = post->GetStepStatus() == fWorldBoundary;
  const G4TrackStatus st  = track->GetTrackStatus();
  if ( leaves )  {
    // The remaining energy leaves the world: escaped, not invisible
    e.leaving   = measurableEnergy(def, ekin_post);
    e.invisible = ekin_pre - ekin_post - e.visible;
  }
  else if ( st == fStopAndKill || st == fKillTrackAndSecondaries )  {
    // The track disappears: all its measurable energy is lost in this step
    e.invisible = measurableEnergy(def, ekin_pre) - e.visible;
  }
  else  {
    // The track survives: the mass terms cancel, use the kinetic energy difference
    e.invisible = ekin_pre - ekin_post - e.visible;
  }
  if ( const auto* secondaries = step->GetSecondaryInCurrentStep() )  {
    for ( const G4Track* sec : *secondaries )  {
      const G4ParticleDefinition* sdef = sec->GetDefinition();
      if ( isNeutrino(sdef->GetPDGEncoding()) )  {
        e.escaped   += sec->GetTotalEnergy();
        e.invisible -= sec->GetTotalEnergy();
      }
      else  {
        e.invisible -= measurableEnergy(sdef, sec->GetKineticEnergy());
      }
    }
  }
  // Floating-point noise of transport steps
  if ( std::abs(e.invisible) < 1e-6 * CLHEP::keV ) e.invisible = 0e0;
  return e;
}
