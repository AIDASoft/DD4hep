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

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <limits>
#include <stdexcept>

namespace dd4hep{

  namespace DDSegmentation {

    namespace {

      /// Split a string at every delimiter, skipping empty tokens
      std::vector<std::string_view> split( std::string_view str, char delim ) {
        std::vector<std::string_view> tokens ;
        std::size_t start = 0 ;
        while( start <= str.size() ) {
          std::size_t end = str.find( delim, start ) ;
          if( end == std::string_view::npos ) end = str.size() ;
          if( end > start ) tokens.push_back( str.substr( start, end - start ) ) ;
          start = end + 1 ;
        }
        return tokens ;
      }

      /// Parse an integer, allowing surrounding whitespace and a leading '+' but no other characters
      int toInt( std::string_view str, std::string_view fieldDesc ) {
        constexpr std::string_view whitespace = " \t\n\v\f\r" ;
        std::string_view num = str ;
        num.remove_prefix( std::min( num.find_first_not_of( whitespace ), num.size() ) ) ;
        num.remove_suffix( num.size() - std::min( num.find_last_not_of( whitespace ) + 1, num.size() ) ) ;
        if( num.size() > 1 && num.front() == '+' && num[1] != '-' ) num.remove_prefix( 1 ) ;

        int val = 0 ;
        const auto [ptr, ec] = std::from_chars( num.data(), num.data() + num.size(), val ) ;
        if( num.empty() || ec != std::errc() || ptr != num.data() + num.size() || val == std::numeric_limits<int>::min() ) {
          throw std::runtime_error( " BitFieldCoder: invalid number '" + std::string( str )
                                    + "' in field description " + std::string( fieldDesc ) ) ;
        }
        return val ;
      }

      std::string toHex( CellID val ) {
        char buf[16] ;
        const auto res = std::to_chars( buf, buf + sizeof( buf ), val, 16 ) ;
        return std::string( buf, res.ptr ) ;
      }
    }

    BitFieldElement::BitFieldElement( const std::string& fieldName,
                                      unsigned fieldOffset, int signedWidth ) :
      _offset( fieldOffset ),
      _width( std::abs( signedWidth ) ),
      _isSigned( signedWidth < 0 ),
      _name( fieldName ) {
    
      // sanity check
      if( _offset > 63 || _offset+_width > 64 ) {
        throw std::runtime_error( " BitFieldElement '" + _name + "': out of range -  offset : "
                                  + std::to_string( _offset ) + " width " + std::to_string( _width ) ) ;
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
  
    FieldID BitFieldElement::value(CellID id) const noexcept { 
      CellID val = ( id & _mask ) >> _offset ;
      if( _isSigned && _width < 64 && ( ( val >> ( _width - 1 ) ) & 1 ) ) { // negative value
        val |= ~CellID(0) << _width ;
      }
      return FieldID( val ) ;
    }

    void BitFieldElement::set(CellID& field, FieldID in) const {
    
      // check range 
      if( in < _minVal || in > _maxVal  ) {
        throw std::runtime_error( " BitFieldElement '" + _name + "': out of range : " + std::to_string( in )
                                  + " for width " + std::to_string( _width ) ) ;
      }
    
      field &= ~_mask ;  // zero out the field's range
      field |=  ( ( CellID( in ) << _offset ) & _mask ) ;
    }
  

    size_t BitFieldCoder::index( std::string_view name ) const {
      if( auto it = _map.find( name ) ; it != _map.end() ) {
        return it->second ;
      }
      throw std::runtime_error( " BitFieldElement: unknown name: " + std::string( name ) ) ;
    }
  
    unsigned BitFieldCoder::highestBit() const noexcept {
      unsigned hb = 0 ;
      for( const auto& f : _fields ) {
        hb = std::max( hb, f.offset() + f.width() ) ;
      }
      return hb ;
    }

    std::string BitFieldCoder::valueString(CellID bitfield) const {
      std::string str ;
      std::string_view sep ;
      for( const auto& f : _fields ) {
        str += sep ;
        str += f.name() + ":" + std::to_string( f.value( bitfield ) ) ;
        sep = "," ;
      }
      return str ;
    }
  
    std::string BitFieldCoder::fieldDescription() const {
      std::string str ;
      std::string_view sep ;
      for( const auto& f : _fields ) {
        str += sep ;
        str += f.name() + ":" + std::to_string( f.offset() ) + ":" + ( f.isSigned() ? "-" : "" ) + std::to_string( f.width() ) ;
        sep = "," ;
      }
      return str ;
    }

    void BitFieldCoder::addField( const std::string& name,  unsigned offset, int width ){

      BitFieldElement bfv( name, offset, width ) ;

      if( _joined & bfv.mask() ) {
        throw std::runtime_error( " BitFieldElement::addField(" + name + "): bits already used " + toHex( _joined )
                                  + " for mask " + toHex( bfv.mask() ) ) ;
      }

      _joined |= bfv.mask() ;
      _map[ name ] = _fields.size() ;
      _fields.push_back( std::move( bfv ) ) ;
    }

    void BitFieldCoder::init( std::string_view initString ) {

      unsigned offset = 0 ;

      for( const auto desc : split( initString, ',' ) ) {

        const auto subfields = split( desc, ':' ) ;

        if( subfields.size() != 2 && subfields.size() != 3 ) {
          throw std::runtime_error( " BitFieldCoder: invalid number of subfields " + std::string( desc ) ) ;
        }

        unsigned thisOffset = offset ;
        if( subfields.size() == 3 ) {
          const int start = toInt( subfields[1], desc ) ;
          if( start < 0 ) {
            throw std::runtime_error( " BitFieldCoder: negative offset in field description " + std::string( desc ) ) ;
          }
          thisOffset = start ;
        }
        const int width = toInt( subfields.back(), desc ) ;

        offset = thisOffset + std::abs( width ) ;

        addField( std::string( subfields[0] ), thisOffset, width ) ;
      }
    }

  } // namespace

} // namespace
