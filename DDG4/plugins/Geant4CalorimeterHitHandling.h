//==========================================================================
//  AIDA Detector description implementation
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : M.Frank
//
//==========================================================================

#ifndef DDG4_GEANT4CALORIMETERHITHANDLING_H
#define DDG4_GEANT4CALORIMETERHITHANDLING_H

// Framework include files
#include <DD4hep/VolumeManager.h>
#include <DDG4/Geant4Data.h>
#include <DDG4/Geant4HitCollection.h>
#include <DDG4/Geant4SensDetAction.h>
#include <DDG4/Geant4TouchableHandler.h>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim   {

    /// Common code to handle the creation of a calorimeter hit.
    template <class HANDLER>
    void handleCalorimeterHit (VolumeID cell,
                               const HitContribution& contrib,
                               Geant4HitCollection& coll,
                               const HANDLER& h,
                               const Geant4Sensitive& sd,
                               const Segmentation& segmentation)
    {
      typedef Geant4Calorimeter::Hit Hit;
      Hit* hit = coll.findByKey<Hit>(cell);
      if( !hit ) {
        DDSegmentation::Vector3D pos;
        Position global;
        /// No volume manager
        if( !sd.useVolumeManager() || !segmentation.isValid() )  {
          pos    = h.avgPosition();
          global = h.localToGlobal(pos);
        }
        else if( !segmentation.cellsSpanVolumes() ) {
          // Convert the position relative to the local readout volume
          // to a global position.
          pos = segmentation.position(cell);
          global = h.localToGlobal(pos);
        }
        else {
          // The segmentation can gang together multiple volumes.
          // In this case, we can't use the transformation we get from
          // the step --- the volume that actually contains the hit
          // may not be the same volume that the segmentation uses
          // for the local coordinate system.  We need to get the
          // actual volID used from the segmentation and then look
          // it up the volume manager to get the proper transformation.
          VolumeID volID = segmentation.volumeID(cell);
          VolumeManager vman_glob = VolumeManager::getVolumeManager(sd.detectorDescription());
          VolumeManager vman = vman_glob.subdetector(sd.id());
          VolumeManagerContext* vc = vman.lookupContext(volID);
          // explicit unit conversion; h.localToGlobal does it internally already
          pos = segmentation.position(cell);
          global = vc->localToWorld(Position(pos)) / dd4hep::mm;
        }
        hit = new Hit(global);
        hit->cellID = cell;
        coll.add(cell, hit);
        Geant4TouchableHandler handler(h.touchable());
        sd.printM2("%s> CREATE hit with deposit:%e MeV  Pos:%8.2f %8.2f %8.2f  %s  [%s]",
                   sd.c_name(),contrib.deposit,pos.X,pos.Y,pos.Z,handler.path().c_str(),
                   coll.GetName().c_str());
        if ( 0 == hit->cellID )  { // for debugging only!
          hit->cellID = cell;
          sd.except("+++ Invalid CELL ID for hit!");
        }
      }
      hit->truth.emplace_back(contrib);
      hit->energyDeposit += contrib.deposit;
    }

  }    // End namespace sim
}      // End namespace dd4hep
#endif // DDG4_GEANT4CALORIMETERHITHANDLING_H
