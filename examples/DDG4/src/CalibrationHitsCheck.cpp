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
#include <DD4hep/Detector.h>
#include <DD4hep/InstanceCount.h>
#include <DDG4/Factories.h>
#include <DDG4/Geant4Context.h>
#include <DDG4/Geant4Data.h>
#include <DDG4/Geant4EnergyBalance.h>
#include <DDG4/Geant4EventAction.h>
#include <DDG4/Geant4HitCollection.h>
#include <DDG4/Geant4Mapping.h>
#include <DDG4/Geant4RunAction.h>
#include <DDG4/Geant4SteppingAction.h>

// Geant4 include files
#include <CLHEP/Units/PhysicalConstants.h>
#include <CLHEP/Units/SystemOfUnits.h>
#include <G4Event.hh>
#include <G4HCofThisEvent.hh>
#include <G4LogicalVolume.hh>
#include <G4ReflectionFactory.hh>
#include <G4Step.hh>
#include <G4VSensitiveDetector.hh>

// C/C++ include files
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim   {

    /// Test action for the Geant4CalibrationCalorimeterAction
    /**
     *  Compares the calibration hits of one calorimeter with the energy of all steps in its
     *  sensitive and passive volumes, and the prompt hits with their step contributions.
     *
     *  \author  M.LeBlanc
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class CalibrationHitsCheck : public Geant4SteppingAction {
      typedef Geant4Calorimeter::Hit Hit;
      std::string              m_detector;
      std::vector<std::string> m_collections;
      bool                     m_checkPrompt { false };
      double                   m_promptMin   { -0.5 };
      double                   m_promptMax   {  1.0 };
      double                   m_tolerance   { 1e-9 };
      double                   m_minEnvelope { -1e0 };
      bool                     m_checkPosition { true };
      Geant4EnergyBalance::Energies m_steps;
      double                   m_envelope    { 0e0 };
      double                   m_runCalib    { 0e0 };
      double                   m_runEnvelope { 0e0 };
      std::unordered_set<const G4LogicalVolume*> m_volumes;
      long                     m_numEvents   { 0 };
      long                     m_numFailed   { 0 };

      /// Collect the hits of a collection by cell ID
      static std::map<long long, const Hit*> hits(G4HCofThisEvent* hce, const std::string& name)  {
        std::map<long long, const Hit*> result;
        for ( int i = 0; hce && i < hce->GetNumberOfCollections(); ++i )  {
          G4VHitsCollection* hc = hce->GetHC(i);
          if ( !hc || hc->GetName() != name.c_str() ) continue;
          Geant4HitCollection* coll = dynamic_cast<Geant4HitCollection*>(hc);
          for ( std::size_t j = 0; coll && j < coll->GetSize(); ++j )  {
            Geant4HitData* data = coll->hit(j);
            const Hit* h = dynamic_cast<const Hit*>(data);
            if ( h ) result[h->cellID] = h;
          }
        }
        return result;
      }
      /// Logical volumes of the subdetector, including reflected copies
      void collectVolumes(Volume vol, std::set<const TGeoVolume*>& seen)  {
        if ( !vol.isValid() || !seen.insert(vol.ptr()).second ) return;
        const auto& g4volumes = Geant4Mapping::instance().data().g4Volumes;
        auto it = g4volumes.find(vol);
        if ( it != g4volumes.end() && it->second )  {
          m_volumes.insert(it->second);
          if ( G4LogicalVolume* refl = G4ReflectionFactory::Instance()->GetReflectedLV(it->second) )
            m_volumes.insert(refl);
        }
        for ( Int_t i = 0; i < vol->GetNdaughters(); ++i )
          collectVolumes(Volume(vol->GetNode(i)->GetVolume()), seen);
      }
      static double sum(const std::map<long long, const Hit*>& hits)  {
        double s = 0e0;
        for ( const auto& h : hits ) s += h.second->energyDeposit;
        return s;
      }
      bool same(double a, double b) const  {
        return std::abs(a - b) <= m_tolerance * std::max(1e0 * CLHEP::GeV, std::abs(b));
      }

    public:
      /// Standard constructor
      CalibrationHitsCheck(Geant4Context* ctxt, const std::string& nam)
        : Geant4SteppingAction(ctxt, nam)
      {
        declareProperty("Detector",        m_detector);
        declareProperty("Collections",     m_collections);
        declareProperty("CheckPrompt",     m_checkPrompt);
        declareProperty("PromptWindowMin", m_promptMin);
        declareProperty("PromptWindowMax", m_promptMax);
        declareProperty("Tolerance",       m_tolerance);
        declareProperty("MinEnvelopeFraction", m_minEnvelope);
        eventAction().callAtBegin(this, &CalibrationHitsCheck::beginEvent);
        eventAction().callAtEnd(this,   &CalibrationHitsCheck::endEvent);
        runAction().callAtEnd(this,     &CalibrationHitsCheck::endRun);
        InstanceCount::increment(this);
      }

      /// Default destructor
      virtual ~CalibrationHitsCheck()  {
        InstanceCount::decrement(this);
      }

      /// End-of-run callback: verdict
      void endRun(const G4Run*)  {
        if ( m_numEvents > 0 )  {
          const double fraction = m_runEnvelope > 0e0 ? m_runCalib / m_runEnvelope : 0e0;
          const bool envelope_ok = m_minEnvelope <= 0e0 || fraction >= m_minEnvelope;
          always("CalibrationHitsCheck: %s. %ld events, %ld failed. Calibration energy / subdetector energy: "
                 "%.6f (minimum %g)", m_numFailed == 0 && envelope_ok ? "PASSED" : "FAILED",
                 m_numEvents, m_numFailed, fraction, m_minEnvelope);
        }
        m_numEvents = m_numFailed = 0;
        m_runCalib  = m_runEnvelope = 0e0;
      }

      /// Begin-of-event callback
      void beginEvent(const G4Event*)  {
        m_steps = Geant4EnergyBalance::Energies();
        m_envelope = 0e0;
        if ( m_volumes.empty() )  {
          std::set<const TGeoVolume*> seen;
          Detector& description = context()->detectorDescription();
          DetElement de = description.detector(m_detector);
          collectVolumes(de.placement().volume(), seen);
          m_checkPosition = description.sensitiveDetector(m_detector).readout().segmentation().isValid();
        }
      }

      /// Stepping callback: energy of the steps in the volumes of the sensitive detector
      virtual void operator()(const G4Step* step, G4SteppingManager*) override  {
        const G4LogicalVolume* lv = step->GetPreStepPoint()->GetTouchable()->GetVolume()->GetLogicalVolume();
        const G4VSensitiveDetector* sd = step->GetPreStepPoint()->GetSensitiveDetector();
        const bool in_sd = sd && sd->GetName() == m_detector.c_str();
        if ( !in_sd && !m_volumes.count(lv) ) return;
        const Geant4EnergyBalance::Energies e = Geant4EnergyBalance::classify(step);
        m_envelope += e.visible + e.invisible + e.escaped;
        if ( !in_sd ) return;
        m_steps.visible   += e.visible;
        m_steps.invisible += e.invisible;
        m_steps.escaped   += e.escaped;
        m_steps.em        += e.em;
      }

      /// End-of-event callback: the checks
      void endEvent(const G4Event* evt)  {
        G4HCofThisEvent* hce = evt->GetHCofThisEvent();
        double calib = 0e0, invisible = 0e0, escaped = 0e0, em = 0e0, visible = 0e0;
        bool   ok = true;
        long   nactive = 0, nprompt = 0;
        for ( const auto& name : m_collections )  {
          const auto active = hits(hce, name);
          const auto cal    = hits(hce, name + "Calib");
          calib     += sum(cal);
          invisible += sum(hits(hce, name + "CalibInvisible"));
          escaped   += sum(hits(hce, name + "CalibEscaped"));
          em        += sum(hits(hce, name + "CalibEM"));
          for ( const auto& a : active )  {
            // Without energy-deposit filter, standard hits may have no energy: no calibration hit
            if ( a.second->energyDeposit <= 0e0 ) continue;
            ++nactive;
            visible += a.second->energyDeposit;
            auto c = cal.find(a.first);
            if ( c == cal.end() ||
                 (m_checkPosition && (c->second->position - a.second->position).R() > 1e-6 * CLHEP::mm) )  {
              error("Event %d: cell %016llX of %s without calibration hit (at the same position).",
                    evt->GetEventID(), a.first, name.c_str());
              ok = false;
            }
          }
          if ( m_checkPrompt )  {
            const auto prompt = hits(hce, name + "CalibPrompt");
            for ( const auto& c : cal )  {
              const double tof = c.second->position.R() / CLHEP::c_light;
              double expected = 0e0;
              for ( const auto& t : c.second->truth )  {
                const double dt = (t.time - tof) / CLHEP::ns;
                if ( dt > m_promptMin && dt < m_promptMax ) expected += t.deposit;
              }
              auto p = prompt.find(c.first);
              const double got = p == prompt.end() ? 0e0 : p->second->energyDeposit;
              ++nprompt;
              if ( std::abs(got - expected) > 1e-9 * CLHEP::GeV )  {
                error("Event %d: prompt energy of cell %016llX: %g GeV, from contributions: %g GeV.",
                      evt->GetEventID(), c.first, got / CLHEP::GeV, expected / CLHEP::GeV);
                ok = false;
              }
            }
          }
        }
        const double steps = m_steps.visible + m_steps.invisible + m_steps.escaped;
        if ( !same(calib, steps) || !same(invisible, m_steps.invisible) ||
             !same(escaped, m_steps.escaped) || !same(em, m_steps.em) )  {
          error("Event %d: calibration hits / steps [GeV]: total %.9g / %.9g, invisible %.9g / %.9g, "
                "escaped %.9g / %.9g, EM %.9g / %.9g", evt->GetEventID(),
                calib / CLHEP::GeV, steps / CLHEP::GeV, invisible / CLHEP::GeV, m_steps.invisible / CLHEP::GeV,
                escaped / CLHEP::GeV, m_steps.escaped / CLHEP::GeV, em / CLHEP::GeV, m_steps.em / CLHEP::GeV);
          ok = false;
        }
        m_runCalib    += calib;
        m_runEnvelope += m_envelope;
        info("Event %d: calibration energy %.6f GeV (steps %.6f GeV, subdetector %.6f GeV), %ld standard hits "
             "with %.6f GeV, %ld prompt cells checked: %s", evt->GetEventID(), calib / CLHEP::GeV, steps / CLHEP::GeV,
             m_envelope / CLHEP::GeV, nactive, visible / CLHEP::GeV, nprompt, ok ? "OK" : "WRONG");
        ++m_numEvents;
        if ( !ok ) ++m_numFailed;
      }
    };
  }    // End namespace sim
}      // End namespace dd4hep

DECLARE_GEANT4ACTION(CalibrationHitsCheck)
