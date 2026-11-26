//==========================================================================
//  AIDA Detector description implementation 
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : F.Gaede, DESY
//
//==========================================================================
#ifndef DD4HEP_DDG4_GEANT4OUTPUT2EDM4hep_H
#define DD4HEP_DDG4_GEANT4OUTPUT2EDM4hep_H

///  Framework include files
#include <DD4hep/Detector.h>
#include <DDG4/EventParameters.h>
#include <DDG4/FileParameters.h>
#include <DDG4/Geant4OutputAction.h>
#include <DDG4/RunParameters.h>
#include <DDG4/Geant4Kernel.h>

/// edm4hep include files
#include <edm4hep/MCParticleCollection.h>
#include <edm4hep/SimTrackerHitCollection.h>
#include <edm4hep/CaloHitContributionCollection.h>
#include <edm4hep/SimCalorimeterHitCollection.h>
#include <edm4hep/EDM4hepVersion.h>
#include <edm4hep/Constants.h>
#if EDM4HEP_BUILD_VERSION < EDM4HEP_VERSION(0, 99, 0)
  using edm4hep::CellIDEncoding;
#else
  using edm4hep::labels::CellIDEncoding;
#endif
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 3)
#include <edm4hep/GeneratorEventParametersCollection.h>
#endif

/// podio include files
#include <podio/CollectionBase.h>
#include <podio/podioVersion.h>
#include <podio/Frame.h>
#include <podio/FrameCategories.h>
#if PODIO_BUILD_VERSION >= PODIO_VERSION(1, 0, 0)
#include <podio/Writer.h>
#else
#if PODIO_BUILD_VERSION >= PODIO_VERSION(0, 99, 0)
#include <podio/ROOTWriter.h>
#else
#include <podio/ROOTFrameWriter.h>
namespace podio {
  using ROOTWriter = podio::ROOTFrameWriter;
}
#endif
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  class ComponentCast;

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {

    class  Geant4ParticleMap;

    /// Base class to output Geant4 event data to EDM4hep
    /**
     *  The calorimeter hit contributions of the same MCParticle can be merged (see mergeCaloContributions).
     *
     *  \author  F.Gaede
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class Geant4Output2EDM4hep : public Geant4OutputAction  {
    protected:
#if PODIO_BUILD_VERSION >= PODIO_VERSION(1, 0, 0)
      using writer_t = podio::Writer;
#else
      using writer_t = podio::ROOTWriter;
#endif
      using floatmap_t = std::map< std::string, float >;
      using intmap_t = std::map< std::string, int >;
      using stringmap_t = std::map< std::string, std::string >;
      using trackermap_t = std::map< std::string, edm4hep::SimTrackerHitCollection >;
      using calorimeterpair_t = std::pair< edm4hep::SimCalorimeterHitCollection, edm4hep::CaloHitContributionCollection >;
      using calorimetermap_t = std::map< std::string, calorimeterpair_t >;
      std::unique_ptr<writer_t>     m_file  { };
      std::atomic_size_t            m_fileUseCount { 0 };
      podio::Frame                  m_frame { };
      edm4hep::MCParticleCollection m_particles { };
      trackermap_t                  m_trackerHits;
      calorimetermap_t              m_calorimeterHits;
      stringmap_t                   m_runHeader;
      intmap_t                      m_eventParametersInt;
      floatmap_t                    m_eventParametersFloat;
      stringmap_t                   m_eventParametersString;
      intmap_t                      m_runParametersInt;
      floatmap_t                    m_runParametersFloat;
      stringmap_t                   m_runParametersString;
      stringmap_t                   m_cellIDEncodingStrings{};
      std::string                   m_section_name      { podio::Category::Event };
      int                           m_runNo             { 0 };
      int                           m_runNumberOffset   { 0 };
      int                           m_eventNo           { 0 };
      int                           m_eventNumberOffset { 0 };
      bool                          m_filesByRun        { false };
      bool                          m_rntuple           { false };
      /// Merge the calorimeter hit contributions of the same MCParticle
      bool                          m_mergeCaloContributions     { false };
      /// Width (ns) of the time bins, aligned to t = 0, for the merging of the contributions: 0 means no time bins
      double                        m_caloContributionTimeWindow { 0. };

      /// RunParameters to be written when file is closed
      std::unique_ptr<RunParameters> m_runParameters = nullptr;
      /// FileParameters  to be written when file is closed
      std::unique_ptr<FileParameters> m_fileParameters = nullptr;
      /// Names of the event weights taken from the event parameters, to be written when file is closed
      std::vector<std::string> m_eventWeightNames {};

      /// Data conversion interface for MC particles to EDM4hep format
      void saveParticles(Geant4ParticleMap* particles);
      /// Store the metadata frame with e.g. the cellID encoding strings
      void saveFileMetaData();
    public:
      /// Standard constructor
      Geant4Output2EDM4hep(Geant4Context* ctxt, const std::string& nam);
      /// Default destructor
      virtual ~Geant4Output2EDM4hep();
      /// Callback to store the Geant4 run information
      virtual void beginRun(const G4Run* run);
      /// Callback to store the Geant4 run information
      virtual void endRun(const G4Run* run);

      /// Callback to store the Geant4 run information
      virtual void saveRun(const G4Run* run);
      /// Callback to store the Geant4 event
      virtual void saveEvent( OutputContext<G4Event>& ctxt);
      /// Callback to store each Geant4 hit collection
      virtual void saveCollection( OutputContext<G4Event>& ctxt, G4VHitsCollection* collection);
      /// Commit data at end of filling procedure
      virtual void commit( OutputContext<G4Event>& ctxt);

      /// begin-of-event callback - creates EDM4hep event and adds it to the event context
      virtual void begin(const G4Event* event);
    protected:
      /// Fill event parameters in EDM4hep event
      template <typename T>
      void saveEventParameters(const std::map<std::string, T >& parameters)   {
        for(const auto& p : parameters) {
          std::stringstream output;
          output << "Saving event parameter: "
                 << std::setw(32) << p.first
                 << std::setw(20) << p.second;
          info(output.str().c_str());
          m_frame.putParameter(p.first, p.second);
        }
      }
    };
    
    template <> void EventParameters::extractParameters(podio::Frame& frame)   {
      for(auto const& p: this->intParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving event parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->fltParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving event parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->strParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving event parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      // This functionality is only present in podio > 0.16.2
      for (auto const& p: this->dblParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving event parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
    }

    template <> void RunParameters::extractParameters(podio::Frame& frame)   {
      for(auto const& p: this->intParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving run parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->fltParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving run parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->strParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving run parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      // This functionality is only present in podio > 0.16.2
      for (auto const& p: this->dblParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving run parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
    }
    template <> void FileParameters::extractParameters(podio::Frame& frame)   {
      for(auto const& p: this->intParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving meta parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->fltParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving meta parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      for(auto const& p: this->strParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving meta parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
      // This functionality is only present in podio > 0.16.2
      for (auto const& p: this->dblParameters()) {
        printout(DEBUG, "Geant4OutputEDM4hep", "Saving meta parameter: %s", p.first.c_str());
        frame.putParameter(p.first, p.second);
      }
    }

  }    // End namespace sim
}      // End namespace dd4hep
#endif // DD4HEP_DDG4_GEANT4OUTPUT2EDM4hep_H

//==========================================================================
//  AIDA Detector description implementation 
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : F.Gaede, DESY
//
//==========================================================================

/// Framework include files
#include <DD4hep/InstanceCount.h>
#include <DD4hep/VolumeManager.h>

#include <DDG4/Geant4HitCollection.h>
#include <DDG4/Geant4DataConversion.h>
#include <DDG4/Geant4SensDetAction.h>
#include <DDG4/Geant4Context.h>
#include <DDG4/Geant4Particle.h>
#include <DDG4/Geant4Data.h>

///#include <DDG4/Geant4Output2EDM4hep.h>
/// Geant4 headers
#include <G4AutoLock.hh>
#include <G4Version.hh>
#include <G4ParticleDefinition.hh>
#include <G4VProcess.hh>
#include <G4Event.hh>
#include <G4Run.hh>
/// use the Geant4 units in namespace CLHEP
#include <CLHEP/Units/SystemOfUnits.h>

/// edm4hep include files
#include <edm4hep/EventHeaderCollection.h>

using namespace dd4hep::sim;
using namespace dd4hep;

#include <DDG4/Factories.h>
DECLARE_GEANT4ACTION(Geant4Output2EDM4hep)

/// Standard constructor
Geant4Output2EDM4hep::Geant4Output2EDM4hep(Geant4Context* ctxt, const std::string& nam)
: Geant4OutputAction(ctxt,nam), m_runNo(0), m_runNumberOffset(0), m_eventNumberOffset(0)
{
  declareProperty("RunHeader",             m_runHeader);
  declareProperty("EventParametersInt",    m_eventParametersInt);
  declareProperty("EventParametersFloat",  m_eventParametersFloat);
  declareProperty("EventParametersString", m_eventParametersString);
  declareProperty("RunParametersInt",      m_runParametersInt);
  declareProperty("RunParametersFloat",    m_runParametersFloat);
  declareProperty("RunParametersString",   m_runParametersString);
  declareProperty("RunNumberOffset",       m_runNumberOffset);
  declareProperty("EventNumberOffset",     m_eventNumberOffset);
  declareProperty("SectionName",           m_section_name);
  declareProperty("FilesByRun",            m_filesByRun);
  declareProperty("RNTuple",               m_rntuple);
  declareProperty("MergeCaloContributions",     m_mergeCaloContributions);
  declareProperty("CaloContributionTimeWindow", m_caloContributionTimeWindow);

  info("Writer is now instantiated ..." );
  InstanceCount::increment(this);
}

/// Default destructor
Geant4Output2EDM4hep::~Geant4Output2EDM4hep()  {
  G4AutoLock protection_lock(mutex());
  InstanceCount::decrement(this);
}

// Callback to store the Geant4 run information
void Geant4Output2EDM4hep::beginRun(const G4Run* run)  {
  G4AutoLock protection_lock(mutex());
  if ( m_caloContributionTimeWindow < 0. )  {
    except("+++ CaloContributionTimeWindow = %g ns: the width of the time bins cannot be negative "
           "(0: no time bins)", m_caloContributionTimeWindow);
  }
  if ( m_caloContributionTimeWindow > 0. && !m_mergeCaloContributions )  {
    warning("+++ CaloContributionTimeWindow = %g ns is ignored, since MergeCaloContributions is not set",
            m_caloContributionTimeWindow);
  }
  std::string fname = m_output;
  m_runNo = run->GetRunID();
  if ( m_filesByRun )    {
    std::size_t idx = m_output.rfind(".");
    if ( idx != std::string::npos )   {
      fname = m_output.substr(0, idx) + _toString(m_runNo, ".run%08d") + m_output.substr(idx);
    }
  }
  // Create the file only when it has not yet beeen created in another thread
  if ( !fname.empty() && !m_file )   {
#if PODIO_BUILD_VERSION >= PODIO_VERSION(1, 0, 0)
    m_file = std::make_unique<podio::Writer>(podio::makeWriter(fname, m_rntuple ? "rntuple" : "default"));
#else
    m_file = std::make_unique<podio::ROOTWriter>(fname);
#endif
    if ( !m_file )   {
      fatal("+++ Failed to open output file: %s", fname.c_str());
    }
    printout( INFO, "Geant4Output2EDM4hep" ,"Opened %s for output", fname.c_str() ) ;
  }
  m_fileUseCount++;
}

/// Callback to store the Geant4 run information
void Geant4Output2EDM4hep::endRun(const G4Run* run)  {
  G4AutoLock protection_lock(mutex());

  Geant4Context* workerCtx = context()->kernel().worker(Geant4Kernel::thread_self(), false).workerContext();
  {
    RunParameters* parameters = workerCtx->run().extension<RunParameters>(false);
    if(parameters) {
      if(m_runParameters) {
        printout(ERROR, "Geant4Output2EDM4hep" ,"Some other thread already stored RunParameters");
      } else {
        m_runParameters = std::make_unique<RunParameters>(*parameters);
      }
    }
  }

  {
    FileParameters* parameters = workerCtx->run().extension<FileParameters>(false);
    if(parameters) {
      if(m_fileParameters) {
        printout(ERROR, "Geant4Output2EDM4hep" ,"Some other thread already stored FileParameters");
      } else {
        m_fileParameters = std::make_unique<FileParameters>(*parameters);
      }
    }
  }

  // Close the file only when this is the last thread using it.
  // Note: Although the use count is atomic, the file pointer is not,
  // and testing it requires locking.
  if ( m_file && m_fileUseCount == 1 )   {
    saveRun(run);
    saveFileMetaData();
    m_file->finish();
    m_file.reset();
  }
  m_fileUseCount--;
}

void Geant4Output2EDM4hep::saveFileMetaData() {
  podio::Frame metaFrame{};
  for (const auto& [name, encodingStr] : m_cellIDEncodingStrings) {
    metaFrame.putParameter(podio::collMetadataParamName(name, CellIDEncoding), encodingStr);
  }
  if (m_fileParameters) {
    m_fileParameters->extractParameters(metaFrame);
    m_fileParameters.reset();
  }
  if (!m_eventWeightNames.empty()) {
    metaFrame.putParameter("EventWeightNames", m_eventWeightNames);
    m_eventWeightNames.clear();
  }
  m_file->writeFrame(metaFrame, podio::Category::Metadata);
}

/// Commit data at end of filling procedure
void Geant4Output2EDM4hep::commit( OutputContext<G4Event>& /* ctxt */)   {
  if ( m_file )   {
    m_frame.put( std::move(m_particles), "MCParticles");
    for (auto it = m_trackerHits.begin(); it != m_trackerHits.end(); ++it)   {
      m_frame.put( std::move(it->second), it->first);
    }
    for (auto& [colName, calorimeterHits] : m_calorimeterHits) {
      m_frame.put( std::move(calorimeterHits.first), colName);
      m_frame.put( std::move(calorimeterHits.second), colName + "Contributions");
    }
    m_file->writeFrame(m_frame, m_section_name);
    m_particles = { };
    m_trackerHits.clear();
    m_calorimeterHits.clear();
    m_frame = {};
    return;
  }
  except("+++ Failed to write output file. [Stream is not open]");
}

/// Callback to store the Geant4 run information
void Geant4Output2EDM4hep::saveRun(const G4Run* run)   {
  // --- write an edm4hep::RunHeader ---------
  // Runs are just Frames with different contents in EDM4hep / podio. We simply
  // store everything as parameters for now
  podio::Frame runHeader {};
  for (const auto& [key, value] : m_runHeader)
    runHeader.putParameter(key, value);

  for (const auto& [key, value] : m_runParametersInt)
    runHeader.putParameter(key, value);

  for (const auto& [key, value] : m_runParametersFloat)
    runHeader.putParameter(key, value);

  for (const auto& [key, value] : m_runParametersString)
    runHeader.putParameter(key, value);

  m_runNo = m_runNumberOffset > 0 ? m_runNumberOffset + run->GetRunID() : run->GetRunID();
  runHeader.putParameter("runNumber", m_runNo);
  runHeader.putParameter("GEANT4Version", G4Version);
  runHeader.putParameter("DD4hepVersion", versionString());
  runHeader.putParameter("detectorName", context()->detectorDescription().header().name());
  if (m_runParameters) {
    m_runParameters->extractParameters(runHeader);
    m_runParameters.reset();
  }
  m_file->writeFrame(runHeader, podio::Category::Run);
}

void Geant4Output2EDM4hep::begin(const G4Event* event)  {
  /// Create event frame object
  m_eventNo = event->GetEventID();
  m_frame = {};
  m_particles = {};
  m_trackerHits.clear();
  m_calorimeterHits.clear();
}

/// Data conversion interface for MC particles to EDM4hep format
void Geant4Output2EDM4hep::saveParticles(Geant4ParticleMap* particles)    {
  typedef detail::ReferenceBitMask<const int> PropertyMask;
  typedef Geant4ParticleMap::ParticleMap ParticleMap;
  const ParticleMap& pm = particles->particleMap;

  m_particles.clear();
  if ( pm.size() > 0 )  {
    size_t cnt = 0;
    // Mapping of ids in the ParticleMap to indices in the MCParticle collection
    std::map<int,int> p_ids;
    std::vector<const Geant4Particle*> p_part;
    p_part.reserve(pm.size());
    // First create the particles
    for (const auto& iParticle : pm) {
      int id = iParticle.first;
      const Geant4ParticleHandle p = iParticle.second;
      PropertyMask mask(p->status);
      //      std::cout << " ********** mcp status : 0x" << std::hex << p->status << ", mask.isSet(G4PARTICLE_GEN_STABLE) x" << std::dec << mask.isSet(G4PARTICLE_GEN_STABLE)  <<std::endl ;
      const G4ParticleDefinition* def = p.definition();
      auto mcp = m_particles.create();
      mcp.setPDG(p->pdgID);
      // Because EDM4hep is switching between vector3f[loat] and vector3d[ouble]
      using MT = decltype(std::declval<edm4hep::MCParticle>().getMomentum().x);
      mcp.setMomentum( {MT(p->psx/CLHEP::GeV),MT(p->psy/CLHEP::GeV),MT(p->psz/CLHEP::GeV)} );
      mcp.setMomentumAtEndpoint( {MT(p->pex/CLHEP::GeV),MT(p->pey/CLHEP::GeV),MT(p->pez/CLHEP::GeV)} );

      double vs_fa[3] = { p->vsx/CLHEP::mm, p->vsy/CLHEP::mm, p->vsz/CLHEP::mm } ;
      mcp.setVertex( vs_fa );

      double ve_fa[3] = { p->vex/CLHEP::mm, p->vey/CLHEP::mm, p->vez/CLHEP::mm } ;
      mcp.setEndpoint( ve_fa );

      mcp.setTime(p->time/CLHEP::ns);
      mcp.setMass(p->mass/CLHEP::GeV);
      mcp.setCharge(def ? def->GetPDGCharge() : 0); // Charge(e+) = 1 !

      // Set generator status
      mcp.setGeneratorStatus(0);
      if( p->genStatus ) {
        mcp.setGeneratorStatus( p->genStatus ) ;
      } else {
        if ( mask.isSet(G4PARTICLE_GEN_STABLE) )             mcp.setGeneratorStatus(1);
        else if ( mask.isSet(G4PARTICLE_GEN_DECAYED) )       mcp.setGeneratorStatus(2);
        else if ( mask.isSet(G4PARTICLE_GEN_DOCUMENTATION) ) mcp.setGeneratorStatus(3);
        else if ( mask.isSet(G4PARTICLE_GEN_BEAM) )          mcp.setGeneratorStatus(4);
        else if ( mask.isSet(G4PARTICLE_GEN_OTHER) )         mcp.setGeneratorStatus(9);
      }

      // Set simulation status
      mcp.setCreatedInSimulation(         mask.isSet(G4PARTICLE_SIM_CREATED) );
      mcp.setBackscatter(                 mask.isSet(G4PARTICLE_SIM_BACKSCATTER) );
      mcp.setVertexIsNotEndpointOfParent( mask.isSet(G4PARTICLE_SIM_PARENT_RADIATED) );
      mcp.setDecayedInTracker(            mask.isSet(G4PARTICLE_SIM_DECAY_TRACKER) );
      mcp.setDecayedInCalorimeter(        mask.isSet(G4PARTICLE_SIM_DECAY_CALO) );
      mcp.setHasLeftDetector(             mask.isSet(G4PARTICLE_SIM_LEFT_DETECTOR) );
      mcp.setStopped(                     mask.isSet(G4PARTICLE_SIM_STOPPED) );
      mcp.setOverlay(                     false );

      //fg: if simstatus !=0 we have to set the generator status to 0:
      if( mcp.isCreatedInSimulation() )
        mcp.setGeneratorStatus( 0 )  ;

#if EDM4HEP_MCPARTICLE_HAS_HELICITY
      mcp.setHelicity(p->spin[2]);
#else
      mcp.setSpin(p->spin);
#endif

      p_ids[id] = cnt++;
      p_part.push_back(p);
    }

    // Now establish parent-daughter relationships
    for(size_t i=0; i < p_ids.size(); ++i)   {
      const Geant4Particle* p = p_part[i];
      auto q = m_particles[i];

      for (const auto& idau : p->daughters) {
        const auto k = p_ids.find(idau);
        if (k == p_ids.end()) {
          fatal("+++ Particle %d: FAILED to find daughter with ID:%d",p->id,idau);
          continue;
        }
        int iqdau = (*k).second;
        auto qdau = m_particles[iqdau];
        q.addToDaughters(qdau);
      }

      for (const auto& ipar : p->parents) {
        if (ipar >= 0) { // A parent ID of -1 means NO parent, because a base of 0 is perfectly legal
          const auto k = p_ids.find(ipar);
          if (k == p_ids.end()) {
            fatal("+++ Particle %d: FAILED to find parent with ID:%d",p->id,ipar);
            continue;
          }
          int iqpar = (*k).second;
          auto qpar = m_particles[iqpar];
          q.addToParents(qpar);
        }
      }
    }
  }
}

/// Callback to store the Geant4 event
void Geant4Output2EDM4hep::saveEvent(OutputContext<G4Event>& ctxt)  {
  EventParameters* parameters = context()->event().extension<EventParameters>(false);
  int runNumber(0), eventNumber(0);
  const int eventNumberOffset(m_eventNumberOffset > 0 ? m_eventNumberOffset : 0);
  const int runNumberOffset(m_runNumberOffset > 0 ? m_runNumberOffset : 0);
  // Weight 1 if the input does not provide one (e.g. particle gun)
  double eventWeight{1};
  // Get event number, run number and parameters from extension ...
  if ( parameters ) {
    runNumber = parameters->runNumber() + runNumberOffset;
    eventNumber = parameters->eventNumber() + eventNumberOffset;
    parameters->extractParameters(m_frame);
#if PODIO_BUILD_VERSION > PODIO_VERSION(0, 99, 0)
    eventWeight = m_frame.getParameter<double>("EventWeights").value_or(1.0);
#else
    eventWeight = m_frame.getParameter<double>("EventWeights");
#endif
  } else { // ... or from DD4hep framework
    runNumber = m_runNo + runNumberOffset;
    eventNumber = ctxt.context->GetEventID() + eventNumberOffset;
  }
  printout(INFO,"Geant4Output2EDM4hep","+++ Saving EDM4hep event %d run %d.", eventNumber, runNumber);

  // this does not compile as create() is we only get a const ref - need to review PODIO EventStore API
  edm4hep::EventHeaderCollection header_collection;

  auto header = header_collection.create();
  header.setRunNumber(runNumber);
  header.setEventNumber(eventNumber);
  header.setWeight(eventWeight);
  //not implemented in EDM4hep ?  header.setDetectorName(context()->detectorDescription().header().name());
  header.setTimeStamp(std::time(nullptr));

  // extract event header, in case we come from edm4hep input
  auto* meh = context()->event().extension<edm4hep::MutableEventHeader>(false);
  if(meh) {
    header.setTimeStamp(meh->getTimeStamp());
    header.setWeight(meh->getWeight());
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 0)
    for (auto const& weight: meh->getWeights()) {
      header.addToWeights(weight);
    }
#endif
  }
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 0)
  // if there is no input eventheader (e.g., HepMC3), store additional weights
  else if ( parameters ) {
    auto const& dblParameters = parameters->dblParameters();
    auto weights = dblParameters.find("EventWeights");
    if (weights != dblParameters.end() && weights->second.size() > 1) {
      for (auto const& weight: weights->second) {
        header.addToWeights(weight);
      }
      auto const& strParameters = parameters->strParameters();
      auto names = strParameters.find("EventWeightNames");
      if (m_eventWeightNames.empty() && names != strParameters.end() &&
          names->second.size() == weights->second.size()) {
        m_eventWeightNames = names->second;
      }
    }
  }
#endif

  m_frame.put(std::move(header_collection), "EventHeader");

#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 3)
  // Attach the generator event parameters again if they are available
  auto* genEvtParams = context()->event().extension<edm4hep::MutableGeneratorEventParameters>(false);
  if (genEvtParams) {
    edm4hep::GeneratorEventParametersCollection genEvtParamsColl{};
    genEvtParamsColl.push_back(*genEvtParams);
    m_frame.put(std::move(genEvtParamsColl), edm4hep::labels::GeneratorEventParameters);
  }
#endif

  saveEventParameters<int>(m_eventParametersInt);
  saveEventParameters<float>(m_eventParametersFloat);
  saveEventParameters<std::string>(m_eventParametersString);

  Geant4ParticleMap* part_map = context()->event().extension<Geant4ParticleMap>(false);
  if ( part_map )   {
    print("+++ Saving %d EDM4hep particles....",int(part_map->particleMap.size()));
    if ( part_map->particleMap.size() > 0 )  {
      saveParticles(part_map);
    }
  }
}

/**
 * Helper struct that can be used together with map::try_emplace to construct
 * the encoding only once per collection (name).
 */
struct LazyEncodingExtraction {
  /// Constructor that does effectively nothing. This will be called in every
  /// try_emplace call
  LazyEncodingExtraction(Geant4HitCollection* coll) : m_coll(coll) {}
  /// Defer the real work to the implicit conversion to std::string that will
  /// only be called if the value is actually emplaced into the map
  operator std::string() const {
    const auto* sd = m_coll->sensitive();
    return dd4hep::sim::Geant4ConversionHelper::encoding(sd->sensitiveDetector());
  }
private:
  Geant4HitCollection* m_coll{nullptr};
};


namespace {

  /// Add to a calorimeter hit the contributions of its Geant4 steps, merged by MCParticle
  /**
   *  Used with the property MergeCaloContributions. The contributions of the steps coming from the same
   *  MCParticle (after the mapping of the tracks to the saved MCParticles) are merged into one, which keeps the
   *  energy deposited by each MCParticle in the hit (e.g. to link hits to MCParticles with energy weights) and
   *  reduces the output size by a large factor for showers. With timeWindow > 0 (property
   *  CaloContributionTimeWindow, in ns) the contributions of the same MCParticle are merged only within the same
   *  time bin [k*timeWindow, (k+1)*timeWindow), aligned to t = 0 and therefore the same for all the MCParticles
   *  and hits, to keep the time structure of the deposits.
   *  A merged contribution has the summed energy and the time of its earliest step; in detailed mode, also the
   *  PDG of the earliest step, the energy-weighted step position and the summed step length.
   */
  void mergeCaloContributions(const Geant4HitData::Contributions& truth, Geant4ParticleMap* pm,
                              edm4hep::MCParticleCollection& particles, int hitCreationMode, double timeWindow,
                              edm4hep::MutableSimCalorimeterHit& sch,
                              edm4hep::CaloHitContributionCollection& contributions)  {
    // group the contributions by MCParticle, in the order in which the MCParticles first contribute to the hit,
    // and sort the contributions of each MCParticle by time
    std::vector<int> particleOrder;
    std::map<int, std::vector<const Geant4HitData::Contribution*> > byParticle;
    for( const auto& c : truth )  {
      int trackID = pm->particleID(c.trackID);
      auto [it, inserted] = byParticle.try_emplace(trackID);
      if ( inserted ) particleOrder.push_back(trackID);
      it->second.push_back(&c);
    }
    // index of the time bin of a contribution
    auto timeBin = [timeWindow](const Geant4HitData::Contribution* c)  {
      return static_cast<std::int64_t>(std::floor(c->time / timeWindow));
    };
    for( int trackID : particleOrder )  {
      auto& contribs = byParticle[trackID];
      std::stable_sort(contribs.begin(), contribs.end(),
                       [](const auto* a, const auto* b) { return a->time < b->time; });
      auto mcp = particles.at(trackID);
      for( std::size_t first = 0; first < contribs.size(); )  {
        // contributions [first, last) are merged: all of them, or those in the same time bin
        std::size_t last = first + 1;
        if ( timeWindow > 0. )  {
          const std::int64_t bin = timeBin(contribs[first]);
          while ( last < contribs.size() && timeBin(contribs[last]) == bin ) ++last;
        }
        else  {
          last = contribs.size();
        }
        double energy = 0., length = 0., x = 0., y = 0., z = 0.;
        bool fastSim = false;
        for( std::size_t k = first; k < last; ++k )  {
          const auto* c = contribs[k];
          energy += c->deposit;
          length += c->length;
          x += c->x * c->deposit;
          y += c->y * c->deposit;
          z += c->z * c->deposit;
          fastSim |= (c->length < 0);
        }
        auto sCaloHitCont = contributions.create();
        sch.addToContributions( sCaloHitCont );
        sCaloHitCont.setEnergy( energy/CLHEP::GeV );
        sCaloHitCont.setTime( contribs[first]->time/CLHEP::ns );
        sCaloHitCont.setParticle( mcp );
#if EDM4HEP_BUILD_VERSION > EDM4HEP_VERSION(1, 0, 0)
        // contributions created via a fast simulation method have a step length of -1
        if ( fastSim ) {
          mcp.setHandledByFastSim(true);
        }
#endif
        if ( hitCreationMode == Geant4Sensitive::DETAILED_MODE )     {
          // energy-weighted position of the steps (position of the earliest step if no energy)
          edm4hep::Vector3f p = energy > 0.
            ? edm4hep::Vector3f(x/energy/CLHEP::mm, y/energy/CLHEP::mm, z/energy/CLHEP::mm)
            : edm4hep::Vector3f(contribs[first]->x/CLHEP::mm, contribs[first]->y/CLHEP::mm, contribs[first]->z/CLHEP::mm);
          sCaloHitCont.setPDG( contribs[first]->pdgID );
          sCaloHitCont.setStepPosition( p );
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 3)
          sCaloHitCont.setStepLength( fastSim ? -1. : length/CLHEP::mm );
#endif
        }
        first = last;
      }
    }
  }
}

/// Callback to store each Geant4 hit collection
void Geant4Output2EDM4hep::saveCollection(OutputContext<G4Event>& /*ctxt*/, G4VHitsCollection* collection)  {
  Geant4HitCollection* coll = dynamic_cast<Geant4HitCollection*>(collection);
  std::string colName = collection->GetName();
  if( coll == nullptr ){
    error(" no Geant4HitCollection:  %s ", colName.c_str());
    return ;
  }
  size_t nhits = collection->GetSize();
  Geant4ParticleMap* pm = context()->event().extension<Geant4ParticleMap>(false);
  debug("+++ Saving EDM4hep collection %s with %d entries.", colName.c_str(), int(nhits));

  // Using try_emplace here to only fill this the first time we come across
  m_cellIDEncodingStrings.try_emplace(colName, LazyEncodingExtraction{coll});

  //-------------------------------------------------------------------
  if( typeid( Geant4Tracker::Hit ) == coll->type().type()  ){
    // Create the hit container even if there are no entries!
    auto& hits = m_trackerHits[colName];
    for(unsigned i=0 ; i < nhits ; ++i){
      auto sth = hits.create();
      const Geant4Tracker::Hit* hit = coll->hit(i);
      const Geant4Tracker::Hit::Contribution& t = hit->truth;
      int   trackID   = pm->particleID(t.trackID);
      auto  mcp       = m_particles.at(trackID);
      const auto& mom = hit->momentum;
      const auto& pos = hit->position;
      edm4hep::Vector3f();
      sth.setCellID( hit->cellID ) ;
      sth.setEDep(hit->energyDeposit/CLHEP::GeV);
      sth.setPathLength(hit->length/CLHEP::mm);
      sth.setTime(hit->truth.time/CLHEP::ns);
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 10, 99)
      sth.setParticle(mcp);
#else
      sth.setMCParticle(mcp);
#endif
      sth.setPosition( {pos.x()/CLHEP::mm, pos.y()/CLHEP::mm, pos.z()/CLHEP::mm} );
      sth.setMomentum( {float(mom.x()/CLHEP::GeV),float(mom.y()/CLHEP::GeV),float(mom.z()/CLHEP::GeV)} );
      auto particleIt = pm->particles().find(trackID);
      if( ( particleIt != pm->particles().end()) ){
        // if the original track ID of the particle is not the same as the
        // original track ID of the hit it was produced by an MCParticle that
        // is no longer stored
        sth.setProducedBySecondary( (particleIt->second->originalG4ID != t.trackID) );
      }
    }
    //-------------------------------------------------------------------
  }
  else if( typeid( Geant4Calorimeter::Hit ) == coll->type().type() ){
    Geant4Sensitive* sd = coll->sensitive();
    int hit_creation_mode = sd->hitCreationMode();
    // Create the hit container even if there are no entries!
    auto& hits = m_calorimeterHits[colName];
    for(unsigned i=0 ; i < nhits ; ++i){
      auto sch = hits.first.create();
      const Geant4Calorimeter::Hit* hit = coll->hit(i);
      const auto& pos = hit->position;
      sch.setCellID( hit->cellID );
      sch.setPosition({float(pos.x()/CLHEP::mm), float(pos.y()/CLHEP::mm), float(pos.z()/CLHEP::mm)});
      sch.setEnergy( hit->energyDeposit/CLHEP::GeV );


      if ( m_mergeCaloContributions )  {
        mergeCaloContributions(hit->truth, pm, m_particles, hit_creation_mode, m_caloContributionTimeWindow,
                               sch, hits.second);
        // the merged contributions replace the individual step contributions added below
        continue;
      }

      // now add the individual step contributions
      for(auto ci=hit->truth.begin(); ci != hit->truth.end(); ++ci){

        auto sCaloHitCont = hits.second.create();
        sch.addToContributions( sCaloHitCont );

        const Geant4HitData::Contribution& c = *ci;
        int trackID = pm->particleID(c.trackID);
        auto mcp = m_particles.at(trackID);
        sCaloHitCont.setEnergy( c.deposit/CLHEP::GeV );
        sCaloHitCont.setTime( c.time/CLHEP::ns );
        sCaloHitCont.setParticle( mcp );

#if EDM4HEP_BUILD_VERSION > EDM4HEP_VERSION(1, 0, 0)
        // In case this contribution has been created via a fast simulation
        // method, the step length has been set to -1 at its creation. All
        // contributions that have gone through "normal" simulation will have a
        // step length >= 0 by definition.
        if (c.length < 0) {
          mcp.setHandledByFastSim(true);
        }
#endif
        if ( hit_creation_mode == Geant4Sensitive::DETAILED_MODE )     {
          edm4hep::Vector3f p(c.x/CLHEP::mm, c.y/CLHEP::mm, c.z/CLHEP::mm);
          sCaloHitCont.setPDG( c.pdgID );
          sCaloHitCont.setStepPosition( p );
#if EDM4HEP_BUILD_VERSION >= EDM4HEP_VERSION(0, 99, 3)
          sCaloHitCont.setStepLength(c.length / CLHEP::mm);
#endif
        }
      }
    }
    //-------------------------------------------------------------------
  } else {
    error("+++ unknown type in Geant4HitCollection %s ", coll->type().type().name());
  }
}
