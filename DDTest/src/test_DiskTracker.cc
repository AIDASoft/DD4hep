#include "DD4hep/DDTest.h"

#include "DD4hep/Detector.h"
#include "DD4hep/DD4hepUnits.h"
#include "DD4hep/Shapes.h"
#include "STR.h"

#include <exception>
#include <iostream>

using namespace dd4hep;

// this should be the first line in your test
static DDTest test( "DiskTracker" );

//=============================================================================

int main(int argc, char** argv ){

  test.log( "test DD4hep_DiskTracker layer and slice dimensions" );

  if( argc < 2 ) {
    std::cout << " usage:  test_DiskTracker DiskTracker.xml " << std::endl;
    exit(1);
  }

  try{

    Detector& description = Detector::getInstance();
    description.fromCompact( argv[1] );

    // layer: inner_z = 100 mm, slices of 1 mm and 3 mm
    DetElement   layer   = description.detector( "Disks" ).child( "Disks_layer0_pos" );
    PlacedVolume l_place = layer.placement();
    Volume       l_vol   = l_place.volume();

    test( STR( Tube( l_vol.solid() ).dZ() / mm ), STR( 2. ), " layer half length" );
    test( STR( l_place.position().z() / mm ), STR( 102. ), " layer position" );

    PlacedVolume slice0 = l_vol->GetNode( 0 );
    PlacedVolume slice1 = l_vol->GetNode( 1 );

    test( STR( Tube( slice0.volume().solid() ).dZ() / mm ), STR( 0.5 ), " slice 0 half length" );
    test( STR( Tube( slice1.volume().solid() ).dZ() / mm ), STR( 1.5 ), " slice 1 half length" );
    test( STR( slice0.position().z() / mm ), STR( -1.5 ), " slice 0 position in layer" );
    test( STR( slice1.position().z() / mm ), STR( 0.5 ), " slice 1 position in layer" );

  } catch( std::exception &e ){

    test.log( e.what() );
    test.error( "exception occurred" );
  }

  Detector::destroyInstance();
  return 0;
}
