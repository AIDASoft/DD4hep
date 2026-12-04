//==========================================================================
//  AIDA Detector description implementation 
//--------------------------------------------------------------------------
// Copyright (C) Organisation europeenne pour la Recherche nucleaire (CERN)
// All rights reserved.
//
// For the licensing terms see $DD4hepINSTALL/LICENSE.
// For the list of contributors see $DD4hepINSTALL/doc/CREDITS.
//
//==========================================================================
#include <DDSegmentation/BitFieldCoder.h>

#include <cmath>
#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace dd4hep{

  namespace DDSegmentation {
  
    BitFieldElement::BitFieldElement( const std::string& fieldName,
                                      unsigned fieldOffset, int signedWidth ) :
      _mask(0), 
      _offset( fieldOffset ),
      _width( abs( signedWidth ) ),
      _minVal(0),
      _maxVal(0),
      _isSigned( signedWidth < 0 ),
      _name( fieldName ) {
    
      // sanity check
      if( _offset > 63 || _offset+_width > 64 ) {
      
        std::stringstream s ;
        s << " BitFieldElement '" << _name << "': out of range -  offset : " 
          << _offset  << " width " << _width  ;
      
        throw( std::runtime_error( s.str() ) ) ;
      }
    
      const CellID lowBits = _width == 64 ? ~CellID(0) : ( CellID(1) << _width ) - 1 ;
      _mask = lowBits << _offset ;

      // compute extreme values for later checks
      if( _isSigned ){
        _maxVal = FieldID( lowBits >> 1 ) ;
        _minVal = -_maxVal - 1 ;
      } else {
        // an unsigned 64 bit field can only be set up to the maximum of FieldID
        _maxVal = _width == 64 ? std::numeric_limits<FieldID>::max() : FieldID( lowBits ) ;
      }
    }
  
    FieldID BitFieldElement::value(CellID id) const { 
      CellID val = ( id & _mask ) >> _offset ;
      if( _isSigned && _width < 64 && ( ( val >> ( _width - 1 ) ) & 1 ) ) { // negative value
        val |= ~CellID(0) << _width ;
      }
      return FieldID( val ) ;
    }

    void BitFieldElement::set(CellID& field, FieldID in) const {
    
      // check range 
      if( in < _minVal || in > _maxVal  ) {
        std::stringstream s ;
        s << " BitFieldElement '" << _name << "': out of range : " << in 
          << " for width " << _width  ; 
        throw( std::runtime_error( s.str() ) );
      }
    
      field &= ~_mask ;  // zero out the field's range
      field |=  ( ( CellID( in ) << _offset ) & _mask ) ;
    }
  



    size_t BitFieldCoder::index( const std::string& name) const {
    
      IndexMap::const_iterator it = _map.find( name ) ;
    
      if( it != _map.end() ) 
      
        return it->second  ;
    
      else
        throw std::runtime_error(" BitFieldElement: unknown name: " + name ) ;
    }
  
    unsigned BitFieldCoder::highestBit() const {
    
      unsigned hb(0) ;
    
      for(unsigned i=0;i<_fields.size();i++){
      
        if( hb < ( _fields[i].offset() + _fields[i].width() ) )
          hb = _fields[i].offset() + _fields[i].width()  ;
      }    
      return hb ;
    }


    std::string BitFieldCoder::valueString(CellID bitfield) const {

      std::stringstream  os ;

      for(unsigned i=0;i<_fields.size();i++){
      
        if( i != 0 )   os << "," ;

        os << _fields[i].name() <<  ":" << _fields[i].value(bitfield) ;

      }
      return os.str() ;
    }
  
    std::string BitFieldCoder::fieldDescription() const {
    
      std::stringstream  os ;
    
      for(unsigned i=0;i<_fields.size();i++){
      
        if( i != 0 )   os << "," ;
      
        os << _fields[i].name() <<  ":"
           << _fields[i].offset() << ":" ;
      
        if(  _fields[i].isSigned()  )
          os << "-" ;
      
        os  << _fields[i].width() ;
      
      }

      return os.str() ;
    }

    void BitFieldCoder::addField( const std::string& name,  unsigned offset, int width ){

      BitFieldElement bfv( name, offset, width ) ;

      if( _joined & bfv.mask()  ) {
      
        std::stringstream s ;
        s << " BitFieldElement::addField(" << name << "): bits already used " << std::hex << _joined
          << " for mask " <<  bfv.mask() ;

        throw( std::runtime_error( s.str() ) ) ;
      
      }

      _joined |= bfv.mask() ;
      _map[ name ] = _fields.size() ;
      _fields.push_back( std::move( bfv ) ) ;

    }

    void BitFieldCoder::init( const std::string& initString) {

      unsigned offset = 0  ;
    
      // need to compute bit field masks and offsets ...
      std::vector<std::string> fieldDescriptors ;
      StringTokenizer t( fieldDescriptors ,',') ;

      std::for_each( initString.begin(), initString.end(), t ) ; 

      for(unsigned i=0; i< fieldDescriptors.size() ; i++ ){
      
        std::vector<std::string> subfields ;
        StringTokenizer ts( subfields ,':') ;
      
        std::for_each( fieldDescriptors[i].begin(), fieldDescriptors[i].end(), ts );

        std::string name ; 
        int  width ; 
        unsigned thisOffset ;

        switch( subfields.size() ){
        
        case 2: 

          name = subfields[0] ; 
          width = atol( subfields[1].c_str()  ) ;
          thisOffset = offset ;

          offset += abs( width ) ;
        
          break ;
        
        case 3: 
          name = subfields[0] ;
          thisOffset = atol( subfields[1].c_str()  ) ;
          width = atol( subfields[2].c_str()  ) ;

          offset = thisOffset + abs( width ) ;

          break ;
        
        default:

          std::stringstream s ;
          s << " BitFieldCoder: invalid number of subfields " 
            <<  fieldDescriptors[i] ;

          throw( std::runtime_error( s.str() ) ) ;
        }

        addField( name , thisOffset, width ) ;
      }
    }




  } // namespace

} // namespace
