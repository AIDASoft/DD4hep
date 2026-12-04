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

#ifndef DDSEGMENTATION_BITFIELDCODER_H
#define DDSEGMENTATION_BITFIELDCODER_H 1

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dd4hep {

  namespace DDSegmentation {

    using FieldID  = int64_t;
    using CellID   = uint64_t;
    using VolumeID = uint64_t;

    /// Helper class for BitFieldCoder that corresponds to one field value. 
    class BitFieldElement   {
  
    public :
      /// Default constructor
      BitFieldElement() = default ;

      /** The standard c'tor.
       * @param  name          name of the field
       * @param  offset        offset of field
       * @param  signedWidth   width of field, negative if field is signed
       */
      BitFieldElement( const std::string& name, unsigned offset, int signedWidth ) ; 

      /// calculate this field's value given an external 64 bit bitmap 
      [[nodiscard]] FieldID value(CellID bitfield) const noexcept ;

      // assign the given value to the bit field
      void set(CellID& bitfield, FieldID value) const ;

      /** The field's name */
      [[nodiscard]] const std::string& name() const noexcept { return _name ; }

      /** The field's offset */
      [[nodiscard]] unsigned offset() const noexcept { return _offset ; }

      /** The field's width */
      [[nodiscard]] unsigned width() const noexcept  { return _width ; }

      /** True if field is interpreted as signed */
      [[nodiscard]] bool isSigned() const noexcept   { return _isSigned ; }

      /** The field's mask */
      [[nodiscard]] CellID mask() const noexcept     { return _mask ; }

      /** Minimal value  */
      [[nodiscard]] FieldID minValue() const noexcept  { return _minVal;  }

      /** Maximal value  */
      [[nodiscard]] FieldID maxValue() const noexcept  { return _maxVal;  }

    protected:
  
      CellID _mask      {};
      unsigned _offset  {};
      unsigned _width   {};
      FieldID _minVal   {};
      FieldID _maxVal   {};
      bool _isSigned    {};
      std::string _name;
    };


  
    /// Helper class for decoding and encoding a bit field of 64bits for convenient declaration
    /** and manipulation of sub fields of various widths.<br>
     *  This is a thread safe re-implementation of the functionality in the deprected BitField64.
     *  
     *  Example:<br>
     *    BitFieldCoder bc("layer:7,system:-3,barrel:3,theta:32:11,phi:11" ) ; <br> 
     *    bc.set( field,  "layer"  , 123 );         <br> 
     *    bc.set( field,  "system" , -4  );         <br> 
     *    bc.set( field,  "barrel" , 7   );         <br> 
     *    bc.set( field,  "theta"  , 180 );         <br> 
     *    bc.set( field,  "phi"    , 270 );         <br> 
     *    ...                                       <br>
     *    int theta = bc.get( field, "theta" ) ;                    <br>
     *    ...                                       <br>
     *    unsigned phiIndex = bc.index("phi") ;     <br>
     *    int phi = bc.get( field, phiIndex ) ;                <br>
     *
     *    @author F.Gaede, DESY
     *    @date  2017-09
     */  
    class BitFieldCoder{
    public :
      using IndexMap = std::map<std::string, unsigned int, std::less<>> ;

    public :
      /// Default constructor
      BitFieldCoder() = default ;
    
      /** The c'tor takes an initialization string of the form:<br>
       *  \<fieldDesc\>[,\<fieldDesc\>...]<br>
       *  fieldDesc = name:[start]:[-]length<br>
       *  where:<br>
       *  name: The name of the field<br>
       *  start: The start bit of the field. If omitted assumed to start 
       *  immediately following previous field, or at the least significant 
       *  bit if the first field.<br>
       *  length: The number of bits in the field. If preceeded by '-' 
       *  the field is signed, otherwise unsigned.<br>
       *  Bit numbering is from the least significant bit (bit 0) to the most 
       *  significant (bit 63). <br>
       *  Example: "layer:7,system:-3,barrel:3,theta:32:11,phi:11"
       */
      BitFieldCoder( const std::string& initString ) {
        init( initString ) ;
      }

      /** return a new 64bit value given as high and low 32bit words.
       */
      [[nodiscard]] static constexpr CellID toLong(unsigned low_Word, unsigned high_Word ) noexcept {
        return (  ( low_Word & 0xffffffffULL ) |  ( ( high_Word & 0xffffffffULL ) << 32 ) ) ; 
      }
    
      /** The low  word, bits 0-31
       */
      [[nodiscard]] static constexpr unsigned lowWord(CellID bitfield) noexcept  { return unsigned( bitfield &  0xffffFFFFUL ); } 

      /** The high  word, bits 32-63
       */
      [[nodiscard]] static constexpr unsigned highWord(CellID bitfield) noexcept { return unsigned( bitfield >> 32); }

      /** get value of sub-field specified by index 
       */
      [[nodiscard]] FieldID get(CellID bitfield, size_t idx) const { 
        return _fields.at(idx).value( bitfield )  ;
      }
    
      /** Access to field through name .
       */
      [[nodiscard]] FieldID get(CellID bitfield, std::string_view name) const {
        return _fields[ index( name ) ].value( bitfield ) ;
      }

      /** set value of sub-field specified by index 
       */
      void set(CellID& bitfield, size_t idx, FieldID value) const { 
        _fields.at(idx).set( bitfield , value )  ;
      }
    
      /** Access to field through name .
       */
      void set(CellID& bitfield, std::string_view name, FieldID value) const {
        _fields[ index( name ) ].set( bitfield, value ) ;
      }

      /** Highest bit used in fields [0-63]
       */
      [[nodiscard]] unsigned highestBit() const noexcept ;

      /** Number of values */
      [[nodiscard]] size_t size() const noexcept { return _fields.size() ; }

      /** Index for field named 'name' 
       */
      [[nodiscard]] size_t index( std::string_view name ) const ;

      /** Const Access to field through name .
       */
      const BitFieldElement& operator[](std::string_view name) const { 
        return _fields[ index( name ) ] ;
      }

      /** Const Access to field through index .
       */
      const BitFieldElement& operator[](unsigned idx) const { 
        return _fields[ idx ] ;
      }

      /** Return a valid description string of all fields
       */
      [[nodiscard]] std::string fieldDescription() const ;

      /** Return a string with a comma separated list of the current sub field values 
       */
      [[nodiscard]] std::string valueString(CellID bitfield) const ;

      [[nodiscard]] const std::vector<BitFieldElement>& fields() const noexcept {
        return _fields;
      }
    
      /** the mask of all the bits used in the description */
      [[nodiscard]] CellID mask() const noexcept { return _joined ; }

    protected:

      /** Add an additional field to the list 
       */
      void addField( const std::string& name,  unsigned offset, int width ); 

      /** Decode the initialization string as described in the constructor.
       *  @see BitFieldCoder( const std::string& initString )
       */
      void init( std::string_view initString ) ;

    protected:
      // -------------- data members:--------------
      std::vector<BitFieldElement> _fields{} ;
      IndexMap  _map{} ;
      CellID    _joined{} ;
    };


    /// Helper class  for string tokenization.
    /**  Usage:<br>
     *    std::vector<std::string> tokens ; <br>
     *    StringTokenizer t( tokens ,',') ; <br>
     *    std::for_each( aString.begin(), aString.end(), t ) ;  <br>
     *
     *    @author F.Gaede, DESY
     *    @date  2013-06
     */
    class [[deprecated("StringTokenizer is no longer used by DD4hep and will be removed")]] StringTokenizer{
      std::vector< std::string >& _tokens ;
      char _del ;
      char _last ;

    public:
    
      /** Only c'tor, give (empty) token vector and delimeter character */
      StringTokenizer( std::vector< std::string >& tokens, char del ) 
        : _tokens(tokens) 
        , _del(del), 
          _last(del) {
      }
    
      /** Operator for use with algorithms, e.g. for_each */
      void operator()(const char& c) { 
        if( c != _del  ) {
          if( _last == _del  ) {
            _tokens.emplace_back("") ; 
          }
          _tokens.back() += c ;
        }
        _last = c ;
      } 
    };

  } // end namespace
} // end namespace
#endif




