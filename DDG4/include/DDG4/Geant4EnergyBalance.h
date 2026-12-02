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
#ifndef DDG4_GEANT4ENERGYBALANCE_H
#define DDG4_GEANT4ENERGYBALANCE_H

// Forward declarations
class G4ParticleDefinition;
class G4Step;

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {

    /// Energy bookkeeping of single Geant4 steps for calorimeter calibration hits.
    /**
     *  Splits the energy lost in a step into visible, invisible and escaped energy.
     *  The measurable energy of a particle follows the ATLAS convention
     *  (Calorimeter/CaloG4Sim, SimulationEnergies), see the DDG4 manual.
     *
     *  \author  M.LeBlanc
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class Geant4EnergyBalance {
    public:
      /// Energy categories of one step
      struct Energies {
        /// Energy deposited in the step (visible energy)
        double visible   { 0e0 };
        /// Electromagnetic part of the visible energy (e+- steps and photo-electric effect)
        double em        { 0e0 };
        /// Invisible energy (binding energy etc.), can be negative
        double invisible { 0e0 };
        /// Energy of the neutrinos produced in the step
        double escaped   { 0e0 };
        /// Measurable energy of the track if it leaves the world volume in this step
        double leaving   { 0e0 };
      };

      /// Measurable energy of a particle with the given kinetic energy
      static double measurableEnergy(const G4ParticleDefinition* definition, double kinetic_energy);
      /// Split the energy lost in one step into its categories
      static Energies classify(const G4Step* step);
    };

  }    // End namespace sim
}      // End namespace dd4hep
#endif // DDG4_GEANT4ENERGYBALANCE_H
