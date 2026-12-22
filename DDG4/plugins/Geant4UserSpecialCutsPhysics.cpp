//==========================================================================
//  AIDA Detector description implementation
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : W. Deconinck
//
//==========================================================================

/** \addtogroup Geant4PhysicsConstructor
 *
 * @{
 * \package Geant4UserSpecialCutsPhysics
 *
 * \brief PhysicsConstructor to attach G4UserSpecialCuts to all long-lived particles

 Geant4 enforces the user limits time_max, track_length_max, ekin_min and range_min
 (see G4UserLimits and dd4hep::sim::Geant4UserLimits) only through the process
 G4UserSpecialCuts. Up to Geant4 11.4 this process was added by G4StepLimiterPhysics
 to all particles that are not short-lived. Since Geant4 11.5 G4StepLimiterPhysics
 only adds G4StepLimiter, so these limits are silently ignored unless
 G4UserSpecialCuts is added in another way.

 This plugin adds G4UserSpecialCuts as a discrete process to all particles that are
 not short-lived, charged and neutral (including optical photons), as
 G4StepLimiterPhysics did up to Geant4 11.4. Particles that already have the
 process (e.g. from G4StepLimiterPhysics with Geant4 < 11.5) are left unchanged,
 so the process is never registered twice.

 The processes of all DDG4 physics list actions are constructed after the ones of
 the Geant4 physics constructors, so the order with respect to G4StepLimiterPhysics
 does not matter.

 *
 * @}
 */
#ifndef DDG4_GEANT4USERSPECIALCUTSPHYSICS_H
#define DDG4_GEANT4USERSPECIALCUTSPHYSICS_H 1

// Framework include files
#include <DDG4/Geant4PhysicsList.h>

// Geant4 include files
#include <G4ParticleDefinition.hh>
#include <G4ParticleTable.hh>
#include <G4ProcessManager.hh>
#include <G4ProcessVector.hh>
#include <G4UserSpecialCuts.hh>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {

    /// Geant4 physics list action to attach G4UserSpecialCuts to all long-lived particles
    /**
     *  Enforces the user limits time_max, track_length_max, ekin_min and range_min,
     *  which G4StepLimiterPhysics no longer does since Geant4 11.5.
     *
     *  \author  W. Deconinck
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class Geant4UserSpecialCutsPhysics : public Geant4PhysicsList    {
    public:
      /// Default constructor
      Geant4UserSpecialCutsPhysics() = delete;
      /// Copy constructor
      Geant4UserSpecialCutsPhysics(const Geant4UserSpecialCutsPhysics&) = delete;
      /// Initializing constructor
      Geant4UserSpecialCutsPhysics(Geant4Context* ctxt, const std::string& nam)
        : Geant4PhysicsList(ctxt, nam)
      {
      }
      /// Default destructor
      virtual ~Geant4UserSpecialCutsPhysics() = default;

      /// Check if the process manager already has a G4UserSpecialCuts process
      static bool hasUserSpecialCuts(const G4ProcessManager* mgr)   {
        const G4ProcessVector* procs = mgr->GetProcessList();
        for ( std::size_t i = 0; i < procs->size(); ++i )   {
          if ( dynamic_cast<const G4UserSpecialCuts*>((*procs)[i]) )
            return true;
        }
        return false;
      }

      /// Callback to construct processes (uses the G4 particle table)
      virtual void constructProcesses(G4VUserPhysicsList* physics_list)  override  {
        this->Geant4PhysicsList::constructProcesses(physics_list);
        G4ParticleTable::G4PTblDicIterator* iter = G4ParticleTable::GetParticleTable()->GetIterator();
        // One process instance shared by all particles, like G4StepLimiterPhysics did
        G4UserSpecialCuts* cuts = nullptr;
        std::size_t num_added = 0, num_present = 0;
        iter->reset();
        while( (*iter)() )   {
          G4ParticleDefinition* particle = iter->value();
          G4ProcessManager*     mgr      = particle->GetProcessManager();
          if ( particle->IsShortLived() || !mgr )   {
            continue;
          }
          if ( hasUserSpecialCuts(mgr) )   {
            debug("+++ %-24s already has G4UserSpecialCuts", particle->GetParticleName().c_str());
            ++num_present;
            continue;
          }
          if ( !cuts )   {
            cuts = new G4UserSpecialCuts();
          }
          mgr->AddDiscreteProcess(cuts);
          debug("+++ %-24s added G4UserSpecialCuts", particle->GetParticleName().c_str());
          ++num_added;
        }
        info("+++ Added G4UserSpecialCuts to %ld particles, %ld particles had it already.",
             long(num_added), long(num_present));
      }
    };
  }
}
#endif   // DDG4_GEANT4USERSPECIALCUTSPHYSICS_H

#include <DDG4/Factories.h>
using namespace dd4hep::sim;
DECLARE_GEANT4ACTION(Geant4UserSpecialCutsPhysics)
