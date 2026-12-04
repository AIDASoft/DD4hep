#include "DD4hep/DDTest.h"
#include <exception>
#include <iostream>
#include <assert.h>
#include <cmath>

#include "DDSegmentation/BitFieldCoder.h"

using namespace std;
using namespace dd4hep;
using namespace DDSegmentation;

//=============================================================================
int main(int /* argc */, char** /* argv */ ){
  // this should be the first line in your test
  DDTest test( "bitfield64" );
 
  try{
    
    // ----- write your tests in here -------------------------------------

    test.log( "test bitfieldcoder" );


    // initialize with a string that uses all 64 bits :
    const BitFieldCoder bf("system:5,side:-2,layer:9,module:8,sensor:8,x:32:-16,y:-16" ) ;

    // set some 'random' values to bf2 
    CellID field = 0  ;
    
    bf.set( field, "layer",  373 );
    bf.set( field, "module", 254 );
    bf.set( field, "sensor", 202 );
    bf.set( field, "side",   1 );
    bf.set( field, "system", 30 );
    bf.set( field, "x",      -310 );
    bf.set( field, "y",      -16710 );


    test(  field , CellID(0xbebafecacafebabeUL)  , " same value 0xbebafecacafebabeUL from individual initialization " ); 


    // make a copy for testing the access
    const BitFieldCoder bf2 = bf ;

    test( bf2.get( field, "layer") ,  373 , " acces field value: layer" );
    test( bf2.get( field, "module"),  254 , " acces field value: module" );
    test( bf2.get( field, "sensor"),  202 , " acces field value: sensor" );
    test( bf2.get( field, "side"),    1   , " acces field value: side" );
    test( bf2.get( field, "system"),  30  , " acces field value: system" );
    test( bf2.get( field, "x"),      -310 , " acces field value: x" );
    test( bf2.get( field, "y"),    -16710 , " acces field value: y" );




    test( bf2.get( field, bf2.index( "layer")) ,  373 , " acces field value: layer" );
    test( bf2.get( field, bf2.index( "module")),  254 , " acces field value: module" );
    test( bf2.get( field, bf2.index( "sensor")),  202 , " acces field value: sensor" );
    test( bf2.get( field, bf2.index( "side")),    1   , " acces field value: side" );
    test( bf2.get( field, bf2.index( "system")),  30  , " acces field value: system" );
    test( bf2.get( field, bf2.index( "x")),      -310 , " acces field value: x" );
    test( bf2.get( field, bf2.index( "y")),    -16710 , " acces field value: y" );


    auto throws = []( auto&& f ) {
      try { f(); } catch( const std::runtime_error& ) { return true; }
      return false;
    };

    // range of the fields
    const BitFieldCoder bfr("u3:3,s3:-3,u32:32,u0:0");
    const BitFieldCoder bf40("s40:-40");
    test( bfr["u3"].minValue(),  FieldID(0), " min value: u3" );
    test( bfr["u3"].maxValue(),  FieldID(7), " max value: u3" );
    test( bfr["s3"].minValue(),  FieldID(-4), " min value: s3" );
    test( bfr["s3"].maxValue(),  FieldID(3), " max value: s3" );
    test( bfr["u32"].maxValue(), FieldID(0xffffffffLL), " max value: u32" );
    test( bf40["s40"].minValue(), FieldID(-(1LL << 39)), " min value: s40" );
    test( bf40["s40"].maxValue(), FieldID((1LL << 39) - 1), " max value: s40" );
    test( bfr["u0"].maxValue(),  FieldID(0), " max value: u0" );

    CellID cid = 0;
    test( throws( [&] { bfr.set( cid, "u3", 8 ); } ), " u3 = 8 out of range" );
    test( throws( [&] { bfr.set( cid, "s3", -5 ); } ), " s3 = -5 out of range" );
    test( throws( [&] { bfr.set( cid, "u0", 1 ); } ), " u0 = 1 out of range" );
    bfr.set( cid, "u3", 7 );
    bfr.set( cid, "s3", -4 );
    bfr.set( cid, "u32", 0xffffffffLL );
    CellID cid40 = 0;
    bf40.set( cid40, "s40", -(1LL << 39) );
    test( bfr.get( cid, "u3" ),  FieldID(7), " acces field value: u3" );
    test( bfr.get( cid, "s3" ),  FieldID(-4), " acces field value: s3" );
    test( bfr.get( cid, "u32" ), FieldID(0xffffffffLL), " acces field value: u32" );
    test( bf40.get( cid40, "s40" ), FieldID(-(1LL << 39)), " acces field value: s40" );

    // fields using all 64 bits
    const BitFieldCoder bfs64("a:-64");
    test( bfs64.mask(), ~CellID(0), " mask of a:-64" );
    cid = 0;
    bfs64.set( cid, "a", -1 );
    test( cid, ~CellID(0), " a:-64 = -1" );
    test( bfs64.get( cid, "a" ), FieldID(-1), " acces field value: a:-64" );

    const BitFieldCoder bfu64("a:64");
    test( bfu64.mask(), ~CellID(0), " mask of a:64" );
    cid = 0;
    bfu64.set( cid, "a", 0x123456789abcdefLL );
    test( bfu64.get( cid, "a" ), FieldID(0x123456789abcdefLL), " acces field value: a:64" );

    // descriptions and values as strings
    test( bf.fieldDescription(), std::string("system:0:5,side:5:-2,layer:7:9,module:16:8,sensor:24:8,x:32:-16,y:48:-16"),
          " field description" );
    test( bf.valueString( field ), std::string("system:30,side:1,layer:373,module:254,sensor:202,x:-310,y:-16710"),
          " value string" );

    // whitespace and a leading '+' around numbers are allowed, empty tokens are skipped
    const BitFieldCoder bfws("a: 3 ,b:8: -4\n,c:+2,,d::3");
    test( bfws["b"].offset(), 8u, " offset with whitespace" );
    test( bfws["b"].width(),  4u, " width with whitespace" );
    test( bfws["b"].isSigned(), true, " signed with whitespace" );
    test( bfws["c"].offset(), 12u, " offset after whitespace" );
    test( bfws["c"].width(),  2u, " width with '+'" );
    test( bfws["d"].offset(), 14u, " offset after empty tokens" );
    test( bfws["d"].width(),  3u, " width after empty tokens" );

    static_assert( BitFieldCoder::toLong( 0x1, 0x2 ) == 0x200000001ULL );
    static_assert( BitFieldCoder::lowWord( 0x200000001ULL ) == 0x1 );
    static_assert( BitFieldCoder::highWord( 0x200000001ULL ) == 0x2 );

    // invalid descriptions
    test( throws( [] { BitFieldCoder("a:65"); } ), " width too large" );
    test( throws( [] { BitFieldCoder("a:4,b:2:4"); } ), " overlapping fields" );
    test( throws( [] { BitFieldCoder("a:3x"); } ), " invalid width" );
    test( throws( [] { BitFieldCoder("a:1:x"); } ), " invalid width" );
    test( throws( [] { BitFieldCoder("a:x:3"); } ), " invalid offset" );
    test( throws( [] { BitFieldCoder("a:+-3"); } ), " invalid sign" );
    test( throws( [] { BitFieldCoder("a:-1:3"); } ), " negative offset" );
    test( throws( [] { BitFieldCoder("a:1:2:3"); } ), " too many subfields" );
    test( throws( [] { BitFieldCoder("a"); } ), " too few subfields" );
    test( throws( [&] { (void)bf.index( "unknown" ); } ), " unknown field name" );


    // --------------------------------------------------------------------


  } catch( exception &e ){
    //} catch( ... ){

    test.log( e.what() );
    test.error( "exception occurred" );
  }

  return 0;
}

//=============================================================================
