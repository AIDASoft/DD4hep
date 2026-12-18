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
#include <DD4hep/VolumeManager.h>
#include <DDG4/Geant4EnergyBalance.h>
#include <DDG4/Geant4FastSimHandler.h>
#include <DDG4/Geant4Mapping.h>
#include <DDG4/Geant4SensDetAction.inl>
#include "Geant4CalorimeterHitHandling.h"

// Geant4 include files
#include <CLHEP/Units/PhysicalConstants.h>
#include <CLHEP/Units/SystemOfUnits.h>
#include <G4LogicalVolume.hh>
#include <G4LogicalVolumeStore.hh>
#include <G4Material.hh>
#include <G4NavigationHistory.hh>
#include <G4ReflectionFactory.hh>
#include <G4TouchableHistory.hh>
#include <G4VPhysicalVolume.hh>
#include <G4VSensitiveDetector.hh>

// C/C++ include files
#include <cmath>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim   {

    /**
     *  \addtogroup Geant4SDActionPlugin
     *
     *  @{
     *  \package Geant4CalibrationCalorimeterAction
     *
     *  \brief Calorimeter sensitive detector writing calibration hits next to the standard hits
     *
     *  The standard hits are filled as by Geant4ScintillatorCalorimeterAction. The calibration
     *  hits contain the energy lost in the whole cell, including its passive layers, split into
     *  visible, invisible and escaped energy (see Geant4EnergyBalance).
     *
     *  \param bool ApplyBirksLaw
     *   - Apply Birks' law to the standard hits (default: true)
     *  \param bool IncludeComponents
     *   - Write the CalibInvisible, CalibEscaped and CalibEM collections (default: true)
     *  \param bool IncludePrompt
     *   - Write the prompt copies of the calibration collections (default: false)
     *  \param double PromptWindowMin, PromptWindowMax
     *   - Prompt time window in ns (default: -0.5, 1.0)
     *  \param bool PromptCorrectForPropagation
     *   - Subtract the time of flight to the cell centre (default: true)
     *  \param string CalibContributions
     *   - MC contributions of the calibration hits: none, track or step (default: none)
     *  \param string PassiveVolumes
     *   - Regular expression on the names or materials of the passive volumes to attach
     *
     * @}
     */
    /// Calorimeter sensitive detector writing calibration hits next to the standard hits
    /**
     *  Geant4SensitiveAction<Geant4CalibrationCalorimeter>
     *
     *  \author  M.LeBlanc
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    struct Geant4CalibrationCalorimeter {
      enum Component    { TOTAL = 0, INVISIBLE, ESCAPED, EM, NCOMPONENTS };
      enum Contribution { CONTRIB_NONE = 0, CONTRIB_TRACK, CONTRIB_STEP };
      static constexpr std::size_t NO_COLLECTION = ~std::size_t(0);

      bool        apply_birks        { true };
      bool        include_components { true };
      bool        include_prompt     { false };
      double      prompt_min         { -0.5 };
      double      prompt_max         {  1.0 };
      bool        prompt_tof         { true };
      std::string contributions      { "none" };
      std::string passive_volumes    { };

      /// Collection identifiers: [prompt][component]
      std::size_t collections[2][NCOMPONENTS] {
        { NO_COLLECTION, NO_COLLECTION, NO_COLLECTION, NO_COLLECTION },
        { NO_COLLECTION, NO_COLLECTION, NO_COLLECTION, NO_COLLECTION } };
      /// Hit collections of the current event: [prompt][component]
      Geant4HitCollection* hits[2][NCOMPONENTS] {
        { nullptr, nullptr, nullptr, nullptr }, { nullptr, nullptr, nullptr, nullptr } };
      Contribution contribution_mode { CONTRIB_NONE };
      bool         attached          { false };
      bool         warned_fastsim    { false };
      std::size_t  map_errors        { 0 };
      /// Named collection (CollectionName) and its key field
      const HitCollection*   named_collection { nullptr };
      const BitFieldElement* named_key        { nullptr };
      /// Sensitive logical volumes of this sensitive detector in the geometry
      std::unordered_set<const G4LogicalVolume*> sensitive;
      /// Passive logical volumes the sensitive detector was attached to
      std::unordered_set<const G4LogicalVolume*> passive;
      /// Mother logical volume -> sensitive daughters
      std::unordered_map<const G4LogicalVolume*, std::vector<G4VPhysicalVolume*> > sensitive_daughters;
      /// Cell ID -> time of flight [ns], cleared every event
      std::unordered_map<VolumeID, double> time_of_flight;
      /// Subdetector volume manager for cell positions
      VolumeManager volume_manager;
      /// Touchable of the sensitive sibling of a passive step, released at the end of the event
      std::unique_ptr<G4NavigationHistory> sibling_history;
      std::unique_ptr<G4TouchableHistory>  sibling_touch;
    };

    namespace {

      typedef Geant4CalibrationCalorimeter CalibData;

      /// Collect the logical volumes of a subdetector and those carrying its sensitive detector
      void collectVolumes(Volume vol, SensitiveDetector sens, const Geant4GeometryInfo& geo,
                          std::set<const TGeoVolume*>& seen, std::unordered_set<const G4LogicalVolume*>& lvs,
                          std::unordered_set<const G4LogicalVolume*>& sensitive)
      {
        if ( !vol.isValid() || !seen.insert(vol.ptr()).second ) return;
        auto it = geo.g4Volumes.find(vol);
        if ( it != geo.g4Volumes.end() && it->second )  {
          const bool is_sensitive = vol.isSensitive() && vol.sensitiveDetector().ptr() == sens.ptr();
          G4LogicalVolume* refl = G4ReflectionFactory::Instance()->GetReflectedLV(it->second);
          for ( G4LogicalVolume* lv : { it->second, refl } )  {
            if ( !lv ) continue;
            lvs.insert(lv);
            if ( is_sensitive ) sensitive.insert(lv);
          }
        }
        for ( Int_t i = 0; i < vol->GetNdaughters(); ++i )
          collectVolumes(Volume(vol->GetNode(i)->GetVolume()), sens, geo, seen, lvs, sensitive);
      }

      /// Check if a cell belongs to the named collection of the action (if any)
      bool inCollection(const CalibData& d, VolumeID cell)  {
        if ( !d.named_collection ) return true;
        const FieldID key = d.named_key->value(cell);
        return key >= d.named_collection->key_min && key <= d.named_collection->key_max;
      }

      /// Global position [mm] of a cell centre, computed like the position of the standard hits
      Position cellCentre(CalibData& d, const Geant4Sensitive& sd, const Segmentation& seg, VolumeID cell,
                          const G4VTouchable* touch)
      {
        if ( seg.isValid() && seg.cellsSpanVolumes() )  {
          if ( !d.volume_manager.isValid() )
            d.volume_manager = VolumeManager::getVolumeManager(sd.detectorDescription()).subdetector(sd.id());
          VolumeManagerContext* vc = d.volume_manager.lookupContext(seg.volumeID(cell));
          return vc->localToWorld(Position(seg.position(cell))) / dd4hep::mm;
        }
        G4ThreeVector local;
        if ( seg.isValid() )  {
          const auto pos = seg.position(cell);
          local.set(pos.X() / dd4hep::mm, pos.Y() / dd4hep::mm, pos.Z() / dd4hep::mm);
        }
        const G4ThreeVector global = touch->GetHistory()->GetTopTransform().Inverse().TransformPoint(local);
        return Position(global.x(), global.y(), global.z());
      }

      /// Add energy (and optionally a contribution) to a calibration hit
      void addCalibHit(CalibData& d, const Geant4Sensitive& sd, const Segmentation& seg,
                       Geant4HitCollection* coll, VolumeID cell, const G4VTouchable* touch,
                       double energy, const HitContribution* contrib)
      {
        typedef Geant4Calorimeter::Hit Hit;
        Hit* hit = coll->findByKey<Hit>(cell);
        if ( !hit )  {
          hit = new Hit(cellCentre(d, sd, seg, cell, touch));
          hit->cellID = cell;
          coll->add(cell, hit);
        }
        hit->energyDeposit += energy;
        if ( !contrib ) return;
        if ( d.contribution_mode == CalibData::CONTRIB_TRACK )  {
          for ( auto& t : hit->truth )  {
            if ( t.trackID == contrib->trackID )  {
              t.deposit += contrib->deposit;
              t.length  += contrib->length;
              if ( contrib->time < t.time ) t.time = contrib->time;
              return;
            }
          }
        }
        hit->truth.emplace_back(*contrib);
      }

      /// Calibration bookkeeping of one step. Returns true if the step is in a cell of this action.
      /** For accepted steps (for_hit) the cell ID of sensitive volumes is also computed for steps
       *  without energy, as the standard hits need it.
       */
      bool calibrate(Geant4Sensitive& sd, CalibData& d, const Segmentation& seg, const G4Step* step,
                     bool for_hit, VolumeID& cell)
      {
        const Geant4EnergyBalance::Energies e = Geant4EnergyBalance::classify(step);
        const double total = e.visible + e.invisible + e.escaped;
        const bool active = total != 0e0 || e.visible > 0e0;
        const G4VTouchable*    touch = step->GetPreStepPoint()->GetTouchable();
        const G4LogicalVolume* lv    = touch->GetVolume(0)->GetLogicalVolume();
        const bool passive = d.passive.count(lv) > 0;
        // A volume attached by another action of this sensitive detector (named collections with
        // different PassiveVolumes) is neither sensitive nor passive for this action
        if ( !passive && !d.sensitive.count(lv) ) return false;
        if ( !active && (passive || !for_hit) ) return false;
        Geant4StepHandler h(step);
        const G4VTouchable* cell_touch = touch;
        try {
          if ( !passive )  {
            cell = sd.cellID(step);
          }
          else  {
            // Passive volume: use the nearest sensitive sibling as cell volume
            auto it = d.sensitive_daughters.find(touch->GetVolume(1)->GetLogicalVolume());
            if ( it == d.sensitive_daughters.end() )  {
              if ( d.map_errors++ < 10 )
                sd.error("+++ No sensitive sibling for passive volume %s", lv->GetName().c_str());
              return false;
            }
            const G4ThreeVector global = 0.5 * (h.prePosG4() + h.postPosG4());
            G4VPhysicalVolume* target = it->second.front();
            if ( it->second.size() > 1 )  {
              const G4ThreeVector local =
                touch->GetHistory()->GetTransform(touch->GetHistoryDepth() - 1).TransformPoint(global);
              double best = -1;
              for ( G4VPhysicalVolume* pv : it->second )  {
                const double dist = (local - pv->GetTranslation()).mag2();
                if ( best < 0 || dist < best ) { best = dist; target = pv; }
              }
            }
            if ( !d.sibling_history ) d.sibling_history = std::make_unique<G4NavigationHistory>();
            if ( !d.sibling_touch )   d.sibling_touch   = std::make_unique<G4TouchableHistory>();
            *d.sibling_history = *touch->GetHistory();
            d.sibling_history->BackLevel();
            d.sibling_history->NewLevel(target, kNormal, target->GetCopyNo());
            d.sibling_touch->UpdateYourself(target, d.sibling_history.get());
            cell_touch = d.sibling_touch.get();
            cell = sd.cellID(cell_touch, global);
          }
        } catch ( const std::exception& ex ) {
          if ( d.map_errors++ < 10 ) sd.error("+++ %s", ex.what());
          return false;
        }
        if ( !inCollection(d, cell) ) return false;
        if ( !active ) return true;

        HitContribution contrib;
        if ( d.contribution_mode != CalibData::CONTRIB_NONE )  {
          contrib = Geant4Calorimeter::Hit::extractContribution(step, false);
          contrib.deposit = total;
        }
        const double values[CalibData::NCOMPONENTS] = { total, e.invisible, e.escaped, e.em };
        bool prompt = false;
        if ( d.include_prompt )  {
          double tof = 0e0;
          if ( d.prompt_tof )  {
            auto it = d.time_of_flight.find(cell);
            if ( it == d.time_of_flight.end() )  {
              const Position p = cellCentre(d, sd, seg, cell, cell_touch);
              it = d.time_of_flight.emplace(cell, std::sqrt(p.Mag2()) * CLHEP::mm / CLHEP::c_light).first;
            }
            tof = it->second;
          }
          const double t = (h.trkTime() - tof) / CLHEP::ns;
          prompt = t > d.prompt_min && t < d.prompt_max;
        }
        for ( int p = 0; p < (prompt ? 2 : 1); ++p )  {
          for ( int k = 0; k < CalibData::NCOMPONENTS; ++k )  {
            if ( d.collections[p][k] == CalibData::NO_COLLECTION || (k > 0 && values[k] == 0e0) ) continue;
            Geant4HitCollection*& coll = d.hits[p][k];
            if ( !coll ) coll = sd.collection(d.collections[p][k]);
            const bool with_contrib = k == 0 && p == 0 && d.contribution_mode != CalibData::CONTRIB_NONE;
            addCalibHit(d, sd, seg, coll, cell, cell_touch, values[k], with_contrib ? &contrib : nullptr);
          }
        }
        return true;
      }
    }

    /// Define the sensitive detector properties
    template <> void Geant4SensitiveAction<Geant4CalibrationCalorimeter>::initialize() {
      declareProperty("ApplyBirksLaw",               m_userData.apply_birks);
      declareProperty("IncludeComponents",           m_userData.include_components);
      declareProperty("IncludePrompt",               m_userData.include_prompt);
      declareProperty("PromptWindowMin",             m_userData.prompt_min);
      declareProperty("PromptWindowMax",             m_userData.prompt_max);
      declareProperty("PromptCorrectForPropagation", m_userData.prompt_tof);
      declareProperty("CalibContributions",          m_userData.contributions);
      declareProperty("PassiveVolumes",              m_userData.passive_volumes);
    }

    /// Define the standard and the calibration hit collections
    template <> void Geant4SensitiveAction<Geant4CalibrationCalorimeter>::defineCollections() {
      CalibData& d = m_userData;
      std::string name = readout().name();
      if ( !m_collectionName.empty() )  {
        // Steps of other collections are rejected on the cell ID: passive volumes have no volume ID,
        // so the Geant4ReadoutVolumeFilter cannot be used.
        for ( const auto& c : readout()->hits )  {
          if ( c.name == m_collectionName )  {
            d.named_collection = &c;
            d.named_key = readout().idSpec().field(c.key);
            break;
          }
        }
        if ( !d.named_collection )
          except("+++ Custom collection name '%s' not defined in the Readout object: %s.",
                 m_collectionName.c_str(), readout().name());
        name = m_collectionName;
      }
      m_collectionID = defineCollection<Geant4Calorimeter::Hit>(name);
      if      ( d.contributions == "none"  ) d.contribution_mode = CalibData::CONTRIB_NONE;
      else if ( d.contributions == "track" ) d.contribution_mode = CalibData::CONTRIB_TRACK;
      else if ( d.contributions == "step"  ) d.contribution_mode = CalibData::CONTRIB_STEP;
      else except("+++ Invalid CalibContributions '%s' (none, track or step).", d.contributions.c_str());
      static const char* suffix[CalibData::NCOMPONENTS] = { "Calib", "CalibInvisible", "CalibEscaped", "CalibEM" };
      for ( int prompt = 0; prompt < (d.include_prompt ? 2 : 1); ++prompt )  {
        for ( int k = 0; k < (d.include_components ? int(CalibData::NCOMPONENTS) : 1); ++k )  {
          const std::string coll = name + suffix[k] + (prompt ? "Prompt" : "");
          d.collections[prompt][k] = defineCollection<Geant4Calorimeter::Hit>(coll);
        }
      }
    }

    /// Attach the sensitive detector to the passive siblings of the sensitive volumes
    template <> void Geant4SensitiveAction<Geant4CalibrationCalorimeter>::begin(G4HCofThisEvent* hce) {
      Geant4Sensitive::begin(hce);
      CalibData& d = m_userData;
      d.time_of_flight.clear();
      for ( auto& row : d.hits )
        for ( auto& h : row ) h = nullptr;
      if ( d.attached ) return;
      d.attached = true;

      // The sensitive volumes are taken from the geometry: with named collections another action
      // of the same sensitive detector may already have attached it to the passive volumes.
      const std::string sd_name = m_sensitive.name();
      std::unordered_set<const G4LogicalVolume*> det_lvs, sensitive_lvs;
      std::set<const TGeoVolume*> seen;
      collectVolumes(m_detector.placement().volume(), m_sensitive, Geant4Mapping::instance().data(),
                     seen, det_lvs, sensitive_lvs);
      G4VSensitiveDetector* g4sd = nullptr;
      for ( const G4LogicalVolume* lv : sensitive_lvs )  {
        G4VSensitiveDetector* sd = lv->GetSensitiveDetector();
        if ( sd && sd->GetName() == sd_name.c_str() ) g4sd = sd;
      }
      if ( sensitive_lvs.empty() || !g4sd )
        except("+++ No sensitive logical volumes found for sensitive detector %s.", sd_name.c_str());
      d.sensitive = sensitive_lvs;

      std::unique_ptr<std::regex> selection;
      if ( !d.passive_volumes.empty() ) selection = std::make_unique<std::regex>(d.passive_volumes);
      std::map<std::string, std::size_t> materials;
      std::size_t num_mothers = 0, num_outside = 0;
      for ( G4LogicalVolume* mother : *G4LogicalVolumeStore::GetInstance() )  {
        std::vector<G4VPhysicalVolume*> sensitive;
        const std::size_t nd = mother->GetNoDaughters();
        for ( std::size_t i = 0; i < nd; ++i )  {
          G4VPhysicalVolume* daughter = mother->GetDaughter(i);
          if ( sensitive_lvs.count(daughter->GetLogicalVolume()) ) sensitive.emplace_back(daughter);
        }
        if ( sensitive.empty() ) continue;
        if ( !det_lvs.count(mother) )  {
          ++num_outside;
          continue;
        }
        ++num_mothers;
        d.sensitive_daughters[mother] = sensitive;
        for ( std::size_t i = 0; i < nd; ++i )  {
          G4LogicalVolume* lv = mother->GetDaughter(i)->GetLogicalVolume();
          if ( sensitive_lvs.count(lv) || !det_lvs.count(lv) ) continue;
          if ( selection && !std::regex_search(lv->GetName(), *selection) &&
               !std::regex_search(lv->GetMaterial()->GetName(), *selection) ) continue;
          G4VSensitiveDetector* other = lv->GetSensitiveDetector();
          if ( other && other != g4sd )  {
            warning("+++ %s: volume %s already has the sensitive detector %s: not attached.",
                    sd_name.c_str(), lv->GetName().c_str(), other->GetName().c_str());
            continue;
          }
          if ( lv->GetNoDaughters() > 0 )
            warning("+++ %s: volume %s has daughter volumes: only its own material is included.",
                    sd_name.c_str(), lv->GetName().c_str());
          lv->SetSensitiveDetector(g4sd);
          if ( d.passive.insert(lv).second ) ++materials[lv->GetMaterial()->GetName()];
        }
      }
      if ( num_outside )
        warning("+++ %s: %ld volumes containing sensitive volumes are outside the subdetector: "
                "their passive daughters are not included.", sd_name.c_str(), long(num_outside));
      std::stringstream str;
      for ( const auto& m : materials ) str << " " << m.first << "(" << m.second << ")";
      info("+++ %s: calibration hits for %ld sensitive and %ld passive logical volumes in %ld mother "
           "volumes. Passive materials:%s", sd_name.c_str(), long(sensitive_lvs.size()), long(d.passive.size()),
           long(num_mothers), str.str().c_str());
      if ( d.include_prompt )
        info("+++ %s: prompt window %g < t%s < %g ns", sd_name.c_str(), d.prompt_min,
             d.prompt_tof ? " - |r_cell|/c" : "", d.prompt_max);
    }

    /// End of event: release the touchable while the Geant4 allocators still exist
    template <> void Geant4SensitiveAction<Geant4CalibrationCalorimeter>::end(G4HCofThisEvent* hce) {
      m_userData.sibling_touch.reset();
      m_userData.sibling_history.reset();
      Geant4Sensitive::end(hce);
    }

    /// Method for generating hit(s) using the information of G4Step object.
    template <> bool
    Geant4SensitiveAction<Geant4CalibrationCalorimeter>::process(const G4Step* step, G4TouchableHistory*) {
      VolumeID cell = 0;
      if ( !calibrate(*this, m_userData, m_segmentation, step, true, cell) ) return true;
      const G4LogicalVolume* lv = step->GetPreStepPoint()->GetTouchable()->GetVolume(0)->GetLogicalVolume();
      if ( m_userData.passive.count(lv) ) return true;
      Geant4StepHandler h(step);
      HitContribution contrib = Geant4Calorimeter::Hit::extractContribution(step, m_userData.apply_birks);
      handleCalorimeterHit(cell, contrib, *collection(m_collectionID), h, *this, m_segmentation);
      mark(h.track);
      return true;
    }

    /// Steps rejected by the filters: calibration hits only
    template <> bool
    Geant4SensitiveAction<Geant4CalibrationCalorimeter>::processRejected(const G4Step* step, G4TouchableHistory*) {
      VolumeID cell = 0;
      calibrate(*this, m_userData, m_segmentation, step, false, cell);
      return false;
    }

    /// GFlash/FastSim interface: standard hits only
    template <> bool
    Geant4SensitiveAction<Geant4CalibrationCalorimeter>::processFastSim(const Geant4FastSimSpot* spot,
                                                                        G4TouchableHistory* /* hist */) {
      Geant4FastSimHandler h(spot);
      // Spots in the attached passive volumes: no standard hit, as for ordinary steps
      if ( !m_userData.sensitive.count(h.touchable()->GetVolume(0)->GetLogicalVolume()) ) return true;
      HitContribution contrib = Geant4Calorimeter::Hit::extractContribution(spot);
      VolumeID cell = 0;
      try {
        cell = cellID(h.touchable(), h.avgPositionG4());
      } catch(std::runtime_error &e) {
        error("+++ %s", e.what());
        return true;
      }
      if ( !inCollection(m_userData, cell) ) return true;
      if ( !m_userData.warned_fastsim )  {
        warning("+++ Fast simulation: calibration hits are not filled for fast-simulated showers.");
        m_userData.warned_fastsim = true;
      }
      handleCalorimeterHit(cell, contrib, *collection(m_collectionID), h, *this, m_segmentation);
      mark(h.track);
      return true;
    }

    typedef Geant4SensitiveAction<Geant4CalibrationCalorimeter> Geant4CalibrationCalorimeterAction;
  }
}

#include <DDG4/Factories.h>
DECLARE_GEANT4SENSITIVE(Geant4CalibrationCalorimeterAction)
