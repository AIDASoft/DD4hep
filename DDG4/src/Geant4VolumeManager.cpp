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

// Framework include files
#include <DD4hep/Printout.h>
#include <DD4hep/Volumes.h>
#include <DD4hep/DetElement.h>
#include <DD4hep/DetectorTools.h>
#include <DD4hep/VolumeManager.h>
#include <DD4hep/detail/VolumeManagerInterna.h>
#include <DDG4/Geant4VolumeManager.h>
#include <DDG4/Geant4TouchableHandler.h>
#include <DDG4/Geant4Mapping.h>

// Geant4 include files
#include <G4VTouchable.hh>
#include <G4LogicalVolume.hh>
#include <G4VPhysicalVolume.hh>

// C/C++ include files
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

//#define VOLMGR_HAVE_DEBUG_INFO  1

#ifdef VOLMGR_HAVE_DEBUG_INFO
/// Namespace for the AIDA detector description toolkit
namespace dd4hep {
  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {

    class Geant4GeometryInfo::DebugInfo  {
    public:
      typedef std::vector<const G4VPhysicalVolume*>  Geant4PlacementPath;
      std::map<Geant4PlacementPath, Placement>       g4Paths;
    };

  }    // End namespace sim
}      // End namespace dd4hep
#endif


/// Namespace for the AIDA detector description toolkit
namespace dd4hep {
  /// Namespace for the Geant4 based simulation part of the AIDA detector description toolkit
  namespace sim {
    /// Print volume ID
    void _print_volumeid(const std::string& tag, const IDDescriptor& iddesc, DDSegmentation::VolumeID volID);

  }    // End namespace sim
}      // End namespace dd4hep

using namespace dd4hep::sim;
using namespace dd4hep;

#include <DDG4/Geant4AssemblyVolume.h>
using VolIDDescriptor = std::pair<VolumeID,std::vector<std::pair<const BitFieldElement*, VolumeID> > >;

namespace  {

  /// Helper class to populate the Geant4 volume manager
  /**
   *  \author  M.Frank
   *  \version 1.0
   *  \ingroup DD4HEP_SIMULATION
   */
  struct Populator {

    typedef std::vector<const TGeoNode*> Chain;
    // typedef std::map<VolumeID,Geant4TouchableHandler::Geant4PlacementPath> Registries;
    typedef std::set<VolumeID> Registries;
    struct ChainHash  {
      std::size_t operator()(const Chain& c) const  {
        return detail::hash64(c.data(), c.size()*sizeof(Chain::value_type));
      }
    };

    /// Reference to the Detector instance
    const Detector&     m_detDesc;
    /// Set of already added entries
    Registries          m_entries;
    /// Reference to Geant4 translation information
    Geant4GeometryInfo& m_geo;
    /// Debug flag for population
    long                m_debug { 0 };
    /// Per-volume cache: does this volume's subtree contain any dd4hep-sensitive volumes?
    std::unordered_map<TGeoVolume*, bool> m_has_sensitive;
    /// Geant4 placements of the assembly imprints indexed by their TGeo placement chain
    std::unordered_map<Chain, const G4VPhysicalVolume*, ChainHash> m_imprints;
    
    /// Default constructor
    Populator(const Detector& description, Geant4GeometryInfo& g, long dbg)
      : m_detDesc(description), m_geo(g), m_debug(dbg)
    {
#ifdef VOLMGR_HAVE_DEBUG_INFO
      if ( nullptr == g.g4DebugInfo )  {
        g.g4DebugInfo = new Geant4GeometryInfo::DebugInfo();
      }
#endif
      for( const auto& [vol, imprints] : g.g4VolumeImprints )  {
        for( const auto& [chain, phys] : imprints )
          m_imprints.emplace(chain, phys);
      }
    }
    /// Default destructor
    ~Populator()  {
#ifdef VOLMGR_HAVE_DEBUG_INFO
      if ( g.g4DebugInfo )  {
        delete g.g4DebugInfo;
        g.g4DebugInfo = nullptr;
      }
#endif
    }
    

    /// Populate the Volume manager
    void populate(DetElement e)  {
      const DetElement::Children& children = e.children();
      m_entries.clear();
      for( const auto& i : children )  {
        DetElement   de = i.second;
        PlacedVolume pv = de.placement();
        if( pv.isValid() )  {
          Chain chain;
          SensitiveDetector sd;
          PlacedVolume::VolIDs ids;
          m_entries.clear();
          chain.emplace_back(m_detDesc.world().placement().ptr());
          scanPhysicalVolume(pv.ptr(), ids, sd, chain);
          continue;
        }
        printout(WARNING, "Geant4VolumeManager",
                 "++ Detector element %s of type %s has no placement.",
                 de.name(), de.type().c_str());
      }
      /// Needed to compute the cellID of parameterized volumes
      for( const auto& pv : m_geo.g4Placements )  {
        if( pv.second->IsParameterised() )
          m_geo.g4Parameterised[pv.second] = pv.first;
        if( pv.second->IsReplicated() )
          m_geo.g4Replicated[pv.second] = pv.first;
      }
      m_entries.clear();
    }

    /// Returns true if vol or any dd4hep-instrumented descendant is sensitive.
    /// Result is cached per-volume so each volume is checked at most once.
    bool hasSensitiveContent(TGeoVolume* vol) {
      auto [it, inserted] = m_has_sensitive.emplace(vol, false);
      if ( !inserted ) return it->second;
      if ( Volume(vol).isSensitive() ) return it->second = true;
      for ( Int_t i = 0, n = vol->GetNdaughters(); i < n; ++i ) {
        TGeoNode* dau = vol->GetNode(i);
        if ( PlacedVolume(dau).data() && hasSensitiveContent(dau->GetVolume()) )
          return it->second = true;
      }
      return false;
    }

    /// Scan a single physical volume and look for sensitive elements below
    void scanPhysicalVolume(const TGeoNode* node, PlacedVolume::VolIDs& ids, SensitiveDetector& sd, Chain& chain) {
      PlacedVolume pv = node;
      Volume       vol = pv.volume();
      const PlacedVolume::VolIDs& pv_ids = pv.volIDs();

      chain.emplace_back(node);
      const std::size_t ids_save = ids.size();
      ids.PlacedVolume::VolIDs::Base::insert(ids.end(), pv_ids.begin(), pv_ids.end());
      if( vol.isSensitive() )  {
        sd = vol.sensitiveDetector();
        if( sd.readout().isValid() )  {
          add_entry(sd, node, ids, chain);
        }
        else  {
          printout(WARNING, "Geant4VolumeManager",
                   "populate: Strange constellation volume %s is sensitive, but has no readout! sd:%p", pv.volume().name(),
                   sd.ptr());
        }
      }
      for( Int_t idau = 0, ndau = node->GetNdaughters(); idau < ndau; ++idau )  {
        TGeoNode* daughter = node->GetDaughter(idau);
        PlacedVolume placement(daughter);
        if( placement.data() && hasSensitiveContent(daughter->GetVolume()) ) {
          scanPhysicalVolume(daughter, ids, sd, chain);
        }
      }
      ids.resize(ids_save);
      chain.pop_back();
    }

    void add_entry(SensitiveDetector sd, const TGeoNode* n, const PlacedVolume::VolIDs& ids, const Chain& nodes) {
      Chain        control;
      Readout      rdout           = sd.readout();
      IDDescriptor iddesc          = rdout.idSpec();
      VolumeID     code            = iddesc.encode(ids);
      PrintLevel   print_action    = (m_debug&Geant4VolumeManager::PRINT_ACTION) ? ALWAYS : m_geo.printLevel;
      PrintLevel   print_chain     = (m_debug&Geant4VolumeManager::PRINT_CHAIN)  ? ALWAYS : m_geo.printLevel;
      PrintLevel   print_res       = (m_debug&Geant4VolumeManager::PRINT_RESULT) ? ALWAYS : m_geo.printLevel;
      bool         print_nodes     = (m_debug&Geant4VolumeManager::PRINT_NODES)  ? true : false;
      Geant4TouchableHandler::Geant4PlacementPath path;
      Registries::const_iterator i = m_entries.find(code);

      if ( isActivePrintLevel(print_action) )
        printout(print_action,"Geant4VolumeManager","+++ Add path:%s vid:%016X",
                 detail::tools::placementPath(nodes, false).c_str(), code);

      if( i == m_entries.end() ) {
        path.reserve(nodes.size());
        for( Chain::const_reverse_iterator k = nodes.rbegin(), kend=nodes.rend(); k != kend; ++k ) {
          const TGeoNode* node = *(k);
          auto g4pit = m_geo.g4Placements.find(node);
          if( g4pit != m_geo.g4Placements.end() )  {
            G4VPhysicalVolume* phys = g4pit->second;
            if( phys->IsParameterised() )  {
              PlacedVolume pv(n);
              PlacedVolumeExtension* ext = pv.data();
              if( nullptr == ext->params->field )  {
                ext->params->field = iddesc.field(ext->volIDs.at(0).first);
              }
            }
            path.emplace_back(phys);
            printout(print_chain, "Geant4VolumeManager",
                     "+++     Chain: Node OK: %s [%s]", node->GetName(), phys->GetName().c_str());
            continue;
          }
          control.insert(control.begin(),node);
          auto imp = m_imprints.find(control);
          if ( imp != m_imprints.end() )  {
            path.emplace_back(imp->second);
            if ( isActivePrintLevel(print_chain) )
              printout(print_chain, "Geant4VolumeManager", "+++     Chain: Node OK: %s %s -> %s",
                       node->GetName(), detail::tools::placementPath(control,false).c_str(),
                       imp->second->GetName().c_str());
            control.clear();
          }
        }
        if ( control.empty() )  {
          path.erase(path.begin()+path.size()-1);
          if ( isActivePrintLevel(print_res) )  {
            printout(print_res, "Geant4VolumeManager", "+++     Encoded Volume  IDs:%s",
                     detail::tools::toString(iddesc,ids,code).c_str());
            printout(print_res, "Geant4VolumeManager", "+++     Map %016X to Geant4 Path:%s",
                     (void*)code, Geant4TouchableHandler::placementPath(path).c_str());
          }
          auto hash = detail::hash64(&path[0], path.size()*sizeof(path[0]));
          bool missing_hash_path = m_geo.g4Paths.find(hash) == m_geo.g4Paths.end();
#ifdef VOLMGR_HAVE_DEBUG_INFO
          {
            bool missing_real_path = m_geo.g4DebugInfo->g4Paths.find(path) == m_geo.g4DebugInfo->g4Paths.end();
            if ( missing_real_path != missing_hash_path )   {
              if ( !path.empty() )
                printout(ERROR,"Geant4VolumeManager"," New   G4 path: %s", Geant4TouchableHandler::placementPath(path).c_str());
              if ( !nodes.empty() )
                printout(ERROR,"Geant4VolumeManager","     TGeo path: %s", detail::tools::placementPath(nodes,false).c_str());
              printout(ERROR,"Geant4VolumeManager",  " Offend.VolIDs: %s", detail::tools::toString(iddesc,ids,code).c_str());
            }
            if ( missing_real_path ) {
              Geant4GeometryInfo::PlacementFlags opt;
              opt.flags.parametrised = path.front()->IsParameterised() ? 1 : 0;
              opt.flags.replicated   = path.front()->IsReplicated()    ? 1 : 0;
              m_geo.g4DebugInfo->g4Paths[path] = { code, opt.value };
            }
          }
#endif
          if ( missing_hash_path ) {
            Geant4GeometryInfo::PlacementFlags opt;
            opt.flags.parametrised = path.front()->IsParameterised() ? 1 : 0;
            opt.flags.replicated   = path.front()->IsReplicated()    ? 1 : 0;
            m_geo.g4Paths[hash]    = { code, opt.value };
            if( m_debug&Geant4VolumeManager::PRINT_VOLIDS )  {
              std::string idstr = iddesc.str(code);
              printout(ALWAYS, "Geant4VolumeManager",
                       "+++     Decoded Volume  IDs: %016llX -> %s", code, idstr.c_str());
            }
            m_entries.emplace(code);
            return;
          }
          /// This is a normal case for parametrized volumes and no error
          if ( !path.empty() && (path.front()->IsParameterised() || path.front()->IsReplicated()) )  {
            return;
          }
          printout(ERROR, "Geant4VolumeManager", "populate: Severe error: Duplicated Geant4 path!!!! %s %s",
                   " [THIS SHOULD NEVER HAPPEN]", Geant4TouchableHandler::placementPath(path).c_str());
          goto Err;
        }
        printout(INFO, "Geant4VolumeManager", "Control block has still %d entries:%s",
                 int(control.size()), detail::tools::placementPath(control,true).c_str());
        print_nodes = true;
        goto Err;
      }
      else  {
        /// This is a normal case for parametrized volumes and no error
        if ( !path.empty() && (path.front()->IsParameterised() || path.front()->IsReplicated()) )  {
          return;
        }
      }
      printout(ERROR, "Geant4VolumeManager", "populate: Severe error: Duplicated Volume entry: 0x%X"
               " [THIS SHOULD NEVER HAPPEN]", code);

    Err:
      if ( i != m_entries.end() )
        printout( ERROR,"Geant4VolumeManager"," Known G4 path: %s", Geant4TouchableHandler::placementPath(path).c_str() );
      if ( !path.empty() )
        printout( ERROR,"Geant4VolumeManager"," New   G4 path: %s", Geant4TouchableHandler::placementPath(path).c_str() );
      if ( !nodes.empty() )  {
        printout( ERROR,"Geant4VolumeManager","     TGeo path: %s", detail::tools::placementPath(nodes,false).c_str() );
        if( print_nodes )  {
          std::string node_path;
          for( std::size_t in=0; in<nodes.size(); ++in )  {
            PlacedVolume pv(nodes[in]);
            node_path += "/";
            node_path += pv.name();
            printout( ALWAYS,"Geant4VolumeManager", "     TGeo Node[%ld]:  %s [%p]  Volids: '%s'",
                      in, node_path.c_str(), (void*)nodes[in], pv.volIDs().str().c_str() );
          }
        }
      }
      printout( ERROR,"Geant4VolumeManager",  " Offend.VolIDs: %s", detail::tools::toString(iddesc,ids,code).c_str() );
      throw std::runtime_error("Failed to populate Geant4 volume manager!");
    }
  };
}

/// Initializing constructor. The tree will automatically be built if possible
Geant4VolumeManager::Geant4VolumeManager(const Detector& description, Geant4GeometryInfo* info, long debug)
  : Handle<Geant4GeometryInfo>(info)  {
  if( info && info->valid )  {
    if( !info->has_volmgr )  {
      Populator p(description, *info, debug);
      printout( ALWAYS, "Geant4VolumeManager", "+++ Populating Geant4 volume manager.");
      p.populate(description.world());
      printout( ALWAYS, "Geant4VolumeManager",
                "+++ Geant4 volume manager populated with %ld sensitive path entries.",
                info->g4Paths.size() );
      if( debug&PRINT_ENTRIES )  {
        int count = 0;
        VolumeManager volmgr = description.volumeManager();
        for( auto it=info->g4Paths.begin(); it != info->g4Paths.end(); ++it, ++count )  {
          VolumeID volid = it->second.volumeID;
          VolumeManagerContext* context = volmgr.lookupContext(volid);
          if( context )  {
            std::string  path = context->element.path();
            PlacedVolume plac = context->volumePlacement();
            SensitiveDetector sens = plac.volume().sensitiveDetector();
            std::string       idstr = sens.idSpec().str(volid);
            printout( ALWAYS, "Geant4VolumeManager", "%8d:  %016X %s -> %s",
                      count, volid, path.c_str(), plac.name());
            printout(ALWAYS, "Geant4VolumeManager", "%8s   %16s %s", "", "", idstr.c_str());
          }
          else  {
            printout( ERROR, "Geant4VolumeManager",
                      "Missing volume manager entry: volume ID %016X", volid);
          }
        }
      }
      info->has_volmgr = true;
    }
    return;
  }
  except("Geant4VolumeManager", "Attempt populate from invalid Geant4 geometry info [Invalid-Info]");
}

/// Helper: Generate placement path from touchable object
std::vector<const G4VPhysicalVolume*>
Geant4VolumeManager::placementPath(const G4VTouchable* touchable, bool exception) const  {
  Geant4TouchableHandler handler(touchable);
  return handler.placementPath(exception);
}

/// Check the validity of the information before accessing it.
bool Geant4VolumeManager::checkValidity() const  {
  if( !isValid() )  {
    except("Geant4VolumeManager", "Attempt to use invalid Geant4 volume manager [Invalid-Handle]");
  }
  else if( !ptr()->valid )  {
    except("Geant4VolumeManager", "Attempt to use invalid Geant4 geometry info [Invalid-Info]");
  }
  return true;
}

namespace  {
  std::string debug_status(const Geant4VolumeManager* mgr)  {
    char text[256];
    auto* p = mgr->ptr();
    if ( p )  {
      ::snprintf(text, sizeof(text), "==> #path entries: %ld valid: %s has_volmgr: %s",
                 p->g4Paths.size(), yes_no(p->valid), yes_no(p->has_volmgr));
      return { text };
    }
    return { "Invalid handle to Geant4GeometryInfo" };
  }
}

/// Access CELLID by Geant4 touchable object
VolumeID Geant4VolumeManager::volumeID(const G4VTouchable* touchable) const  {
  Geant4TouchableHandler handler(touchable);
  std::vector<const G4VPhysicalVolume*> path = handler.placementPath();
  if( !isValid() )  {
    printout(INFO, "Geant4VolumeManager", "+++   INVALID Geant4VolumeManager handle.");
    return NonExisting;
  }
  else if( !ptr()->valid )  {
    printout(INFO, "Geant4VolumeManager", "+++   INVALID Geant4VolumeManager [Not initialized]");
    return NonExisting;
  }
  else if( path.empty() )  {
    printout(INFO, "Geant4VolumeManager", "+++   EMPTY volume Geant4 Path: %s",
             Geant4TouchableHandler::placementPath(path).c_str());
    return NonExisting;
  }
  else  {
    uint64_t hash = detail::hash64(&path[0], sizeof(path[0])*path.size());
    auto i = ptr()->g4Paths.find(hash);
    if( i != ptr()->g4Paths.end() )  {
      const auto& e = (*i).second;
      VolumeID volid = e.volumeID;
      /// No parametrization or replication.
      if( e.flags == 0 )  {
        return volid;
      }
      const auto& paramterised = ptr()->g4Parameterised;
      const auto& replicated   = ptr()->g4Replicated;
      /// This is incredibly slow .... but what can I do ? Need a better idea.
      for( std::size_t j=0; j < path.size(); ++j )  {
        const auto* phys = path[j];
        if( phys->IsParameterised() )  {
          int copy_no = touchable->GetCopyNumber(j);
          const auto it = paramterised.find(phys);
          if( it != paramterised.end() )  {
            //printout(INFO,"Geant4VolumeManager",
            //         "Copy number:   %ld  <--> %ld", copy_no, long(phys->GetCopyNo()));
            const auto* field = (*it).second.data()->params->field;
            volid |= IDDescriptor::encode(field, copy_no);
            continue;
          }
          except("Geant4VolumeManager",
                 "Error  Geant4VolumeManager::volumeID(const G4VTouchable* touchable)");
        }
        else if( phys->IsReplicated() )   {
          int copy_no = touchable->GetCopyNumber(j);
          const auto it = replicated.find(phys);
          if( it != replicated.end() )  {
            const auto* field = (*it).second.data()->params->field;
            volid |= IDDescriptor::encode(field, copy_no);
            continue;
          }
          except("Geant4VolumeManager",
                 "Error  Geant4VolumeManager::volumeID(const G4VTouchable* touchable)");
        }
      }
      return volid;
    }
    if( !path[0] )  {
      printout(INFO, "Geant4VolumeManager", "+++   Bad Geant4 volume path: \'%s\' [invalid path] %s",
               Geant4TouchableHandler::placementPath(path).c_str(), debug_status(this).c_str());
      return InvalidPath;
    }
    else if( !path[0]->GetLogicalVolume()->GetSensitiveDetector() )  {
      printout(DEBUG, "Geant4VolumeManager", "+++   Bad Geant4 volume path: \'%s\' [insensitive] %s",
               Geant4TouchableHandler::placementPath(path).c_str(), debug_status(this).c_str());
      return Insensitive;
    }
    printout(INFO, "Geant4VolumeManager",
             "+++   Bad Geant4 volume path: \'%s\' [missing entry] %s",
             Geant4TouchableHandler::placementPath(path).c_str(), debug_status(this).c_str());
    return NonExisting;
  }
  printout(INFO, "Geant4VolumeManager", "+++   Bad Geant4 volume path: \'%s\' %s",
           Geant4TouchableHandler::placementPath(path).c_str(), yes_no(path.empty()));
  return NonExisting;
}

/// Access fully decoded volume fields  by placement path
void Geant4VolumeManager::volumeDescriptor(const std::vector<const G4VPhysicalVolume*>& path,
                                           VolIDDescriptor& vol_desc) const
{
  vol_desc.second.clear();
  vol_desc.first = NonExisting;
  if( !path.empty() && checkValidity() )  {
    auto hash = detail::hash64(&path[0], sizeof(path[0])*path.size());
    auto i = ptr()->g4Paths.find(hash);
    if( i != ptr()->g4Paths.end() )  {
      VolumeID vid = (*i).second.volumeID;
      G4LogicalVolume* lvol = path[0]->GetLogicalVolume();
      if( lvol->GetSensitiveDetector() ) {
        const auto* node = path[0];
        const auto& pm = ptr()->g4Placements;
        for( const auto& ipm : pm )  {
          if ( ipm.second == node )  {
            PlacedVolume      pv  = ipm.first;
            SensitiveDetector sd  = pv.volume().sensitiveDetector();
            IDDescriptor      dsc = sd.readout().idSpec();
            vol_desc.first = vid;
            dsc.decodeFields(vid, vol_desc.second);
            return;
          }
        }
      }
      vol_desc.first = Insensitive;
      return;
    }
    if( !path[0] )
      vol_desc.first = InvalidPath;
    else if( !path[0]->GetLogicalVolume()->GetSensitiveDetector() )
      vol_desc.first = Insensitive;
    else
      vol_desc.first = NonExisting;
  }
}

/// Access fully decoded volume fields by Geant4 touchable object
void Geant4VolumeManager::volumeDescriptor(const G4VTouchable* touchable,
                                           VolIDDescriptor&    vol_desc)  const  {
  volumeDescriptor(placementPath(touchable), vol_desc);
}
