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

 /** \addtogroup Geant4Action
 *
 @{
   \package Geant4ParticleHandler
 * \brief Geant4Action to collect the MC particle information.
 *
 *
@}
 */

#ifndef DDG4_GEANT4PARTICLEHANDLER_H
#define DDG4_GEANT4PARTICLEHANDLER_H

// Framework include files
#include <DDG4/Geant4Primary.h>
#include <DDG4/Geant4GeneratorAction.h>
#include <DDG4/Geant4MonteCarloTruth.h>

// Forward declarations
class G4Step;
class G4Track;
class G4Event;
class G4SteppingManager;
class G4VSensitiveDetector;

/// Namespace for the AIDA detector description toolkit
namespace dd4hep {

  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {

    // Forward declarations
    class Geant4UserParticleHandler;

    /// Geant4Action to collect the MC particle information.
    /**
     *  Extract the relevant particle information during the simulation step.
     *
     *  This procedure works as follows:
     *  - At the beginning of the event generation the object registers itself as
     *    Monte-Carlo truth handler to the event context.
     *  - At the begin of each track action a particle candidate is created and filled
     *    with all properties known at this time.
     *  - At each stepping action a flag is set if the step produced secondaries.
     *  - Sensitive detectors call the MC truth handler if a hit was created.
     *    This fact is remembered.
     *  - At the end of the tracking action a first decision is taken if the candidate is to be
     *    kept for the final record.
     *  - At the end of the event action finally all particles are reduced to the
     *    final record. This logic can be overridden by a user handler to be attached.
     *  .
     *  Any of these actions may be intercepted by a {\tt{Geant4UserParticleHandler}}
     *  attached to the particle handler.
     *  See class {\tt{Geant4UserParticleHandler}} for details.
     *
     *  \author  M.Frank
     *  \version 1.0
     *  \ingroup DD4HEP_SIMULATION
     */
    class Geant4ParticleHandler : public Geant4GeneratorAction, public Geant4MonteCarloTruth  {
    public:
      typedef Geant4ParticleMap::Particle         Particle;
      typedef Geant4ParticleMap::ParticleMap      ParticleMap;
      typedef Geant4ParticleMap::TrackEquivalents TrackEquivalents;
#if defined(__CINT__) || defined(__MAKECINT__) || defined(G__DICTIONARY)
      // Need to force to public for the ROOT dictionary
    public:
#else
    private:
#endif
      /// No default constructor
      Geant4ParticleHandler();
      /// No assignment operator
      Geant4ParticleHandler& operator=(const Geant4ParticleHandler& c);

    public:
      typedef std::vector<std::string> Processes;

    protected:

      /** Property variables used to configure the object */
      /// Property: Steer printout at tracking action begin
      bool m_printStartTracking  { false };
      /// Property: Steer printout at tracking action end
      bool m_printEndTracking    { false };
      /// Property: Flag to keep all particles generated
      bool m_keepAll             { false };
      /// Property: Flag if the handler is executed in standalone mode and hence must manage particles
      // Looks to be unused: bool m_ownsParticles       { false };
      /// Property: Energy cut below which particles are not collected, but assigned to the parent
      double m_kinEnergyCut      { 0e0   };
      /// Property: Minimal distance after which the vertexIsNotEndpointOfParent flag is set
      double m_minDistToParentVertex  {  };
      /// Property: All the processes of which the decay products will be explicitly stored
      Processes m_processNames        {  };

      /** Object variables, which are constant after initialization */
      /// User action pointer
      std::vector<Geant4UserParticleHandler*> m_userHandlers  {  };

      /** EVENT DEPENDENT: variables containing data depending on the current event. */
      /// Global particle identifier. Obtained at the begin of the event.
      int               m_globalParticleID;
      /// Primary map
      Geant4PrimaryMap* m_primaryMap            { nullptr };
      /// Local buffer about the 'current' G4Track
      Particle          m_currTrack;
      /// Map with stored MC Particles
      ParticleMap       m_particleMap;
      /// Map with stored MC Particles that were suspended by the stepping action
      ParticleMap       m_suspendedPM;
      bool              m_haveSuspended = false;
      /// Map associating the G4Track identifiers with identifiers of existing MCParticles
      TrackEquivalents  m_equivalentTracks;
      /// Cache of the sensitive type of each Geant4 sensitive detector (nullptr: not a DDG4 sensitive detector)
      std::unordered_map<const G4VSensitiveDetector*, const std::string*> m_sensitiveTypes;
      /// Last entry looked up in m_sensitiveTypes (consecutive tracks are mostly in the same SD)
      const G4VSensitiveDetector* m_lastSensitive     { nullptr };
      const std::string*          m_lastSensitiveType { nullptr };

      /// Recombine particles and associate the to parents with cleanup
      int recombineParents();
      /// Clear particle maps
      void clear();
      /// Check the record consistency
      void checkConsistency()  const;
      /// Sensitive type of g4 (cached), or nullptr if g4 is null or not a DDG4 sensitive detector
      const std::string* sensitiveTypeOf(G4VSensitiveDetector* g4);

      /// Rebase the simulated tracks, so that they fit to the generator particles
      void rebaseSimulatedTracks(int base);
      /// Debugging: Dump Geant4 particle map
      void dumpMap(const char* tag) const;

      /// set the endpointIsNotVertexOfParentFlag at the end of the event
      void setVertexEndpointBit();

    public:
      /// Standard constructor
      Geant4ParticleHandler(Geant4Context* context, const std::string& nam);
      /// Default destructor
      virtual ~Geant4ParticleHandler();
      /// Adopt the user particle handler
      bool adopt(Geant4Action* action);
      /// Event generation action callback
      virtual void operator()(G4Event* event)  override;
      /// User stepping callback
      virtual void step(const G4Step* step, G4SteppingManager* mgr);
      /// Pre-event action callback
      virtual void beginEvent(const G4Event* event);
      /// Post-event action callback
      virtual void endEvent(const G4Event* event);
      /// Pre-track action callback
      virtual void begin(const G4Track* track);
      /// Post-track action callback
      virtual void end(const G4Track* track);

      /// Mark a Geant4 track to be kept for later MC truth analysis. Default flag: CREATED_HIT
      virtual void mark(const G4Track* track)  override;
      /// Store a track
      virtual void mark(const G4Track* track, int reason)  override;
      /// Mark a Geant4 track of the step to be kept for later MC truth analysis. Default flag: CREATED_HIT
      virtual void mark(const G4Step* step)  override;
      /// Store a track produced in a step to be kept for later MC truth analysis
      virtual void mark(const G4Step* step, int reason)  override;

      /// Default callback to be answered if the particle should be dropped if NO user handler is installed
      static bool defaultDropParticle(const Particle& particle);

      [[deprecated("Use more appropriately named defaultDropParticle instead")]]
      static bool defaultKeepParticle(Particle& particle) {
        return defaultDropParticle(particle);
      }
    };
  }    // End namespace sim
}      // End namespace dd4hep

#endif // DDG4_GEANT4PARTICLEHANDLER_H
