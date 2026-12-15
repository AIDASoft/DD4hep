//==========================================================================
//  AIDA Detector description implementation 
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
// Author     : F.Gaede DESY
//
//==========================================================================

#include <string>

namespace { 
  struct UserData { 
    float length ;
    float radius ;
    float phi0 ;
    int   symmetry ;
    int   systemID ;
    std::string encoding ;

  }; 
}

// Framework include files
#define SURFACEINSTALLER_DATA UserData
#define DD4HEP_USE_SURFACEINSTALL_HELPER DD4hep_CaloFaceBarrelSurfacePlugin
#include "DD4hep/Printout.h"
#include "DD4hep/SurfaceInstaller.h"
#include "DDRec/DetectorData.h"
#include "DDRec/Surface.h"
#include "DDSegmentation/BitField64.h"

namespace{
  
  /// helper class for a planar surface placed into a polyhedral calorimeter barrel 
  class CaloBarrelPlaneImpl : public  dd4hep::rec::VolPlaneImpl   {
    double _length, _width ;

  public:
    /// standard c'tor with all necessary arguments - origin is (0,0,0) if not given.
    CaloBarrelPlaneImpl( dd4hep::rec::SurfaceType typ,
                         double thickness_inner ,double thickness_outer, 
                         dd4hep::rec::Vector3D u_val ,dd4hep::rec::Vector3D v_val ,
                         dd4hep::rec::Vector3D n_val , dd4hep::rec::Vector3D o_val, 
                         dd4hep::Volume vol, int id_val ) :
      dd4hep::rec::VolPlaneImpl( typ, thickness_inner,thickness_outer, u_val, v_val, n_val, o_val, vol, id_val),
      _length(0),_width(0) {}
    
    void setData( double length, double width){
      _length = length ;
      _width = width ;
    }

    void setID( dd4hep::CellID id_val ) { _id = id_val ; }
    
    // overwrite to include points inside the inner radius of the barrel 
    bool insideBounds(const dd4hep::rec::Vector3D& point, double epsilon) const  override  {
      dd4hep::rec::Vector2D uvVec = globalToLocal( point ) ;
      
      return ( std::abs ( distance( point ) ) < epsilon )  &&  
        std::abs( uvVec[0] ) < _width/2. &&  std::abs( uvVec[1] ) < _length/2. ; 
    }
    
    /// create outer bounding lines for the given symmetry of the polyhedron
    virtual std::vector< std::pair<dd4hep::rec::Vector3D, dd4hep::rec::Vector3D> >
    getLines(unsigned)  override  {
      
      std::vector< std::pair<dd4hep::rec::Vector3D, dd4hep::rec::Vector3D> >  lines ;
      
      lines.push_back( std::make_pair( origin()+_width/2.*u()+_length/2.*v(), origin()-_width/2.*u()+_length/2.*v() ) ) ;
      lines.push_back( std::make_pair( origin()-_width/2.*u()+_length/2.*v(), origin()-_width/2.*u()-_length/2.*v() ) ) ;
      lines.push_back( std::make_pair( origin()-_width/2.*u()-_length/2.*v(), origin()+_width/2.*u()-_length/2.*v() ) ) ;
      lines.push_back( std::make_pair( origin()+_width/2.*u()-_length/2.*v(), origin()+_width/2.*u()+_length/2.*v() ) ) ;
      
      return lines; 
    }
  };
  
  typedef dd4hep::rec::VolSurfaceHandle<CaloBarrelPlaneImpl> CaloBarrelPlane ;


  /// helper class for a cylindrical surface placed into a cylindrical calorimeter barrel (symmetry=0)
  class CaloBarrelCylinderImpl : public  dd4hep::rec::VolCylinderImpl   {
    double _length ;

  public:
    /// standard c'tor with all necessary arguments - the rho of the origin defines the radius of the cylinder
    CaloBarrelCylinderImpl( dd4hep::Volume vol, dd4hep::rec::SurfaceType typ,
                            double thickness_inner ,double thickness_outer,
                            dd4hep::rec::Vector3D o_val ) :
      dd4hep::rec::VolCylinderImpl( vol, typ, thickness_inner, thickness_outer, o_val ),
      _length(0) {}

    void setData( double length){
      _length = length ;
    }

    void setID( dd4hep::CellID id_val ) { _id = id_val ; }

    // overwrite to bound the cylinder in z by the given length instead of the volume shape
    bool insideBounds(const dd4hep::rec::Vector3D& point, double epsilon) const  override  {
      return ( std::abs ( distance( point ) ) < epsilon )  &&
        std::abs( point.z() - origin().z() ) < _length/2. ;
    }

    virtual double length_along_u() const  override  { return 2. * M_PI * origin().rho() ; }
    virtual double length_along_v() const  override  { return _length ; }

    /// create circles at both ends of the cylinder and a few lines along z
    virtual std::vector< std::pair<dd4hep::rec::Vector3D, dd4hep::rec::Vector3D> >
    getLines(unsigned nMax)  override  {

      std::vector< std::pair<dd4hep::rec::Vector3D, dd4hep::rec::Vector3D> >  lines ;

      const unsigned n  = ( nMax > 32 ? nMax/2 : 16 ) ;
      const double   r  = origin().rho() ;
      const double   z0 = origin().z() ;

      for(unsigned i=0 ; i < n ; ++i){
        double gam0 = 2.* M_PI *   i   / n ;
        double gam1 = 2.* M_PI * (i+1) / n ;
        for( double z : { z0 - _length/2. , z0 + _length/2. } ){
          lines.push_back( std::make_pair( dd4hep::rec::Vector3D( r*cos(gam0), r*sin(gam0), z ),
                                           dd4hep::rec::Vector3D( r*cos(gam1), r*sin(gam1), z ) ) ) ;
        }
        if( i % (n/4) == 0 ){
          lines.push_back( std::make_pair( dd4hep::rec::Vector3D( r*cos(gam0), r*sin(gam0), z0 - _length/2. ),
                                           dd4hep::rec::Vector3D( r*cos(gam0), r*sin(gam0), z0 + _length/2. ) ) ) ;
        }
      }
      return lines;
    }
  };

  /// handle for CaloBarrelCylinderImpl, analogous to dd4hep::rec::VolCylinder
  class CaloBarrelCylinder : public dd4hep::rec::VolSurface {
  public:
    CaloBarrelCylinder( dd4hep::Volume vol, dd4hep::rec::SurfaceType typ,
                        double thickness_inner ,double thickness_outer, dd4hep::rec::Vector3D o_val ) :
      dd4hep::rec::VolSurface( new CaloBarrelCylinderImpl( vol, typ, thickness_inner, thickness_outer, o_val ) ) {}

    CaloBarrelCylinderImpl* operator->() { return static_cast<CaloBarrelCylinderImpl*>( _surf ) ; }
  };

  
  template <> void Installer<UserData>::handle_arguments(int argc, char** argv)   {
    for(int i=0; i<argc; ++i)  {
      char* ptr = ::strchr(argv[i],'=');
      if ( ptr )  {
        std::string name( argv[i] , ptr ) ;
        double value = dd4hep::_toDouble(++ptr);
        
        printout(dd4hep::DEBUG,"DD4hep_CaloFaceBarrelSurfacePlugin", "argument[%d] = %s = %f" , i, name.c_str() , value  ) ;

        if(      name=="length"    ) data.length     = value ; 
        else if( name=="radius"  ) data.radius   = value ; 
        else if( name=="phi0"    ) data.phi0     = value ; 
        else if( name=="symmetry") data.symmetry = value ; 
        else if( name=="systemID") data.systemID   = value ; 
        else if( name=="encoding") data.encoding = ptr ; 
        else {
          printout(dd4hep::WARNING,"DD4hep_CaloFaceBarrelSurfacePlugin", "unknown parameter:  %s ", name.c_str() ) ;
        }
      }
    }
  }  
  
  /// Install measurement surfaces
  template <typename UserData> 
    void Installer<UserData>::install(dd4hep::DetElement component, dd4hep::PlacedVolume pv)  {
    
    dd4hep::Volume comp_vol = pv.volume();
    
    double length   = data.length ;
    double symmetry = data.symmetry ;
    double radius   = data.radius ;
    double phi0     = data.phi0 ;  

    //    if( symmetry ) radius /= cos( M_PI / symmetry ) ; 
    

    double inner_thickness = 1e-6 ;
    double outer_thickness = 1e-6 ;
    
    printout(dd4hep::INFO,"DD4hep_CaloFaceBarrelSurfacePlugin", "install tracking surfaces for :  %s ", component.name() ) ;


    dd4hep::DDSegmentation::BitField64 bf( "system:5,side:-2,layer:9,module:8,sensor:8" ) ;
    // dd4hep::DDSegmentation::BitField64 bf( data.encoding ) ;

    bf["system"] = data.systemID ;
    

    // symmetry=0: cylindrical calorimeter, install a single cylindrical surface
    if( symmetry == 0 ){

      bf["module"] = 0 ;

      dd4hep::rec::Vector3D o( radius , 0. , 0. );

      CaloBarrelCylinder surf(comp_vol,Type(Type::Cylinder,Type::Helper,Type::Sensitive), inner_thickness, outer_thickness, o);

      surf->setData( length ) ;
      surf->setID( bf.getValue() ) ;

      addSurface(component,surf);

      stopScanning() ;
      return ;
    }

    double width = 2. * radius * tan( M_PI / symmetry ) ;

    double alpha = ( symmetry ? 2.* M_PI / symmetry : 0. ) ;
      
    for(unsigned i=0 ; i < symmetry ; ++i){

      bf["module"] =  i ; 

      double gam = phi0 + alpha/2. + i*alpha;

      dd4hep::rec::Vector3D 
        u( cos(gam+M_PI/2.), sin(gam+M_PI/2.), 0. ),
        v(          0.     ,        0.       , 1. ), 
        n(        cos(gam) ,        sin(gam) , 0. ),
        o( radius*cos(gam) , radius*sin(gam) , 0. );
      
      CaloBarrelPlane surf(comp_vol,Type(Type::Helper,Type::Sensitive), inner_thickness, outer_thickness, u, v, n, o);

      surf->setData( length, width ) ;
      surf->setID( bf.getValue() ) ;
      
      addSurface(component,surf);

    }      

    // stop scanning the hierarchy any further
    stopScanning() ;
  }
  

}// namespace
