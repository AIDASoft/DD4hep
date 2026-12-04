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
#include <DD4hep/InstanceCount.h>
#include <DDG4/Factories.h>
#include <DDG4/Geant4EnergyBalance.h>
#include <DDG4/Geant4EventAction.h>
#include <DDG4/Geant4RunAction.h>
#include <DDG4/Geant4SteppingAction.h>

// Geant4 include files
#include <CLHEP/Units/SystemOfUnits.h>
#include <G4Event.hh>
#include <G4PrimaryParticle.hh>
#include <G4PrimaryVertex.hh>

// C/C++ include files
#include <algorithm>
#include <cmath>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim   {

    /// Stepping action checking the energy balance of every event
    /**
     *  Visible, invisible and escaped energy of all steps plus the energy leaving the world
     *  must add up to the measurable energy of the primary particles (see Geant4EnergyBalance).
     *  Prints "EnergyBalance: PASSED" or "FAILED" at the end of the run.
     *
     *  \param double Tolerance (default: 1e-8) on |sum / E0 - 1|
     *
     *  \author  M.LeBlanc
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class Geant4EnergyBalanceAction : public Geant4SteppingAction {
      double m_tolerance { 1e-8 };
      double m_sum       { 0e0 };
      double m_maxDev    { 0e0 };
      long   m_numEvents { 0 };

    public:
      /// Standard constructor
      Geant4EnergyBalanceAction(Geant4Context* ctxt, const std::string& nam)
        : Geant4SteppingAction(ctxt, nam)
      {
        declareProperty("Tolerance", m_tolerance);
        eventAction().callAtBegin(this, &Geant4EnergyBalanceAction::beginEvent);
        eventAction().callAtEnd(this,   &Geant4EnergyBalanceAction::endEvent);
        runAction().callAtEnd(this,     &Geant4EnergyBalanceAction::endRun);
        InstanceCount::increment(this);
      }

      /// Default destructor
      virtual ~Geant4EnergyBalanceAction()  {
        InstanceCount::decrement(this);
      }

      /// Begin-of-event callback
      void beginEvent(const G4Event*)  {
        m_sum = 0e0;
      }

      /// Stepping callback
      virtual void operator()(const G4Step* step, G4SteppingManager*) override  {
        const Geant4EnergyBalance::Energies e = Geant4EnergyBalance::classify(step);
        m_sum += e.visible + e.invisible + e.escaped + e.leaving;
      }

      /// End-of-event callback
      void endEvent(const G4Event* evt)  {
        double e0 = 0e0;
        for ( int iv = 0; iv < evt->GetNumberOfPrimaryVertex(); ++iv )  {
          for ( const G4PrimaryParticle* p = evt->GetPrimaryVertex(iv)->GetPrimary(); p; p = p->GetNext() )  {
            if ( p->GetG4code() ) e0 += Geant4EnergyBalance::measurableEnergy(p->GetG4code(), p->GetKineticEnergy());
          }
        }
        const double dev = e0 > 0e0 ? m_sum / e0 - 1e0 : 0e0;
        m_maxDev = std::max(m_maxDev, std::abs(dev));
        ++m_numEvents;
        debug("Event %d: E0 %.4f GeV, sum/E0 - 1 = %+.3e", evt->GetEventID(), e0 / CLHEP::GeV, dev);
      }

      /// End-of-run callback
      void endRun(const G4Run*)  {
        if ( m_numEvents > 0 )
          always("EnergyBalance: %s. %ld events, max |sum/E0 - 1| = %.3e (tolerance %.1e)",
                 m_maxDev <= m_tolerance ? "PASSED" : "FAILED", m_numEvents, m_maxDev, m_tolerance);
        m_numEvents = 0;
        m_maxDev    = 0e0;
      }
    };
  }    // End namespace sim
}      // End namespace dd4hep

DECLARE_GEANT4ACTION(Geant4EnergyBalanceAction)
