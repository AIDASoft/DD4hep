//==========================================================================
//  AIDA Detector description implementation 
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : A.Sailer
//
//=========================================================================

// Class include file
#include "Geant4EventSeed.h"

// Framework include files
#include <DD4hep/InstanceCount.h>
#include <DD4hep/Printout.h>

#include <DDG4/EventParameters.h>
#include <DDG4/Geant4EventAction.h>
#include <DDG4/Geant4StackingAction.h>
#include <DDG4/Geant4Random.h>
#include <DDG4/Factories.h>

#include <CLHEP/Random/EngineFactory.h>

//Geant includes
#include <G4Run.hh>
#include <G4Event.hh>
#include <G4EventManager.hh>
#include <G4StackManager.hh>

using namespace dd4hep::sim;

/// Standard constructor
Geant4EventSeed::Geant4EventSeed(Geant4Context* c, const std::string& typ) : Geant4RunAction(c, typ),
									     m_initialSeed(0),
									     m_runID(0),
									     m_type(typ),
									     m_initialised(false),
									     m_primariesEventID(-1)
{
  Geant4Action::generatorAction().callAtBegin(this,&Geant4EventSeed::setSeedForPrimaries);
  // Re-seed after GeneratePrimaries so file-based generators' SetEventID is visible.
  Geant4Action::eventAction().callAtBegin(this,&Geant4EventSeed::beginEvent);
  InstanceCount::increment(this);
}

/// Default destructor
Geant4EventSeed::~Geant4EventSeed() {
  InstanceCount::decrement(this);
}

/// begin-of-run callback
void Geant4EventSeed::begin(const G4Run* run) {

  if(not m_initialised){
    m_initialised = true;
    m_initialSeed = Geant4Random::instance()->engine()->getSeed();
  }

  m_runID = run->GetRunID();

  dd4hep::printout( dd4hep::INFO, m_type, "Get RunID: runID=%u", m_runID );

}

/// begin-of-event callback
void Geant4EventSeed::beginEvent(const G4Event* evt) {
  dd4hep::printout(dd4hep::DEBUG, m_type, "EventSeed:: At beginEvent");
  setSeed(evt, true);
}

/// begin-of-event callback
void Geant4EventSeed::setSeedForPrimaries(const G4Event* evt) {
  dd4hep::printout(dd4hep::DEBUG, m_type, "EventSeed:: At generatePrimaries");
  // since this is before we read input files we cannot expect parameters to be present
  // different stream than in beginEvent, so that the simulation does not reuse the random numbers of the generators
  setSeed(evt, false, 1);
  m_primariesEventID = evt->GetEventID();
}

/// called by Geant4EventSeedPrimaries after an input action
void Geant4EventSeed::reseedPrimaries(const G4Event* evt) {
  // only if the input changed the event ID: with several inputs, the next ones continue the same random sequence
  if ( evt->GetEventID() == m_primariesEventID ) return;
  dd4hep::printout(dd4hep::DEBUG, m_type, "EventSeed:: event ID changed by the input from %d to %d",
                   m_primariesEventID, evt->GetEventID());
  setSeed(evt, false, 1);
  m_primariesEventID = evt->GetEventID();
}

/// general function for setting the seed, called by other callbacks
void Geant4EventSeed::setSeed(const G4Event* evt, bool checkForEventParameters, unsigned int stream) {

  Geant4Random *rndm = Geant4Random::instance();

  //Trying to use event and run id from the Geant4 event, unless we have them also in the EventParameters
  //Both are kept local: m_runID is owned by the begin-of-run callback and must not be overwritten here,
  //otherwise the value would leak into the calls that asked not to look at the EventParameters
  unsigned int eventID = evt->GetEventID();
  unsigned int runID   = m_runID;

  if(checkForEventParameters) {
    //Get EventParameters from the context
    EventParameters* parameters = context()->event().extension<EventParameters>(false);
    if(parameters) {
      //Unset numbers are negative in the EventParameters, keep the Geant4 values in that case
      if(parameters->eventNumber() < 0) {
        dd4hep::printout(dd4hep::DEBUG, m_type,
                         "EventSeed::setSeed: eventParameters have unset eventNumber=%d, keeping eventID=%u",
                         parameters->eventNumber(), eventID);
      } else {
        eventID = parameters->eventNumber();
      }
      if(parameters->runNumber() < 0) {
        dd4hep::printout(dd4hep::DEBUG, m_type,
                         "EventSeed::setSeed: eventParameters have unset runNumber=%d, keeping runID=%u",
                         parameters->runNumber(), runID);
      } else {
        runID = parameters->runNumber();
      }
      dd4hep::printout(dd4hep::DEBUG, m_type,
                       "EventSeed::setSeed: Found eventParameters: eventID=%u, runID=%u",
                       eventID, runID);
    } else {
      dd4hep::printout(dd4hep::DEBUG, m_type,
                       "EventSeed::setSeed: Did not find eventParameters");
    }
  }

  unsigned int newSeed = hash( m_initialSeed, eventID, runID, stream );
  dd4hep::printout(dd4hep::INFO, m_type,
                   "EventSeed::setSeed: eventID=%u, runID=%u initialSeed=%u, stream=%u, newSeed=%u",
                   eventID, runID, m_initialSeed, stream, newSeed );

  rndm->setSeed(newSeed);

  if (dd4hep::printLevel() <= dd4hep::DEBUG) {
    rndm->showStatus();
  }

}

/// Standard constructor
Geant4EventSeedPrimaries::Geant4EventSeedPrimaries(Geant4Context* c, const std::string& nam)
  : Geant4GeneratorAction(c, nam), m_seeder(nullptr)
{
  declareProperty("EventSeeder", m_seederName = "EventSeeder");
  InstanceCount::increment(this);
}

/// Default destructor
Geant4EventSeedPrimaries::~Geant4EventSeedPrimaries() {
  InstanceCount::decrement(this);
}

/// Callback to generate primary particles
void Geant4EventSeedPrimaries::operator()(G4Event* evt) {
  if ( !m_seeder ) {
    m_seeder = dynamic_cast<Geant4EventSeed*>(runAction().get(m_seederName));
    if ( !m_seeder ) {
      except("No Geant4EventSeed run action with the name %s", m_seederName.c_str());
    }
  }
  m_seeder->reseedPrimaries(evt);
}

DECLARE_GEANT4ACTION(Geant4EventSeed)
DECLARE_GEANT4ACTION(Geant4EventSeedPrimaries)
