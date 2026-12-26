/**
 * @file RouteCode.cpp
 * @brief Journey codes: 70 bits in Crockford's base 32, from the top: version 1, style 2, length 3, two places of 28
 *        bits each, check 8.
 * @author Rene Weller
 */
#include "RouteCode.h"

#include "Data.h"
#include "Rng.h"

#include <cctype>
#include <cstring>
#include <unordered_map>

namespace sunstreak
{

namespace
{

constexpr const char *Alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   ///< Crockford's base 32

/**
 * @brief The check of a code's other bits.
 * @param[in] head  version, style and length
 * @param[in] a     the start's hash
 * @param[in] b     the destination's
 * @return eight bits
 */
uint32_t checkOf( uint32_t head, uint32_t a, uint32_t b )
{
    return static_cast<uint32_t>( hash64( hash64( ( static_cast<uint64_t>( a ) << 32 ) | b ) ^ head ^ 0x70D7E5ull ) & 255 );
}

/**
 * @brief The places by their hash.
 * @return them
 */
const std::unordered_map<uint32_t, BiomeE> &byHash()
{
    static DataCache<std::unordered_map<uint32_t, BiomeE>> cache;
    return cache.get(
        []
        {
            std::unordered_map<uint32_t, BiomeE> out;
            for ( BiomeE b : plannablePlaces() ) out.emplace( placeHash( b ), b );
            return out;
        } );
}

}   // namespace

uint32_t placeHash( BiomeE place )
{
    uint32_t h = 2166136261u;   // FNV-1a
    for ( const char c : biomeKey( place ) ) h = ( h ^ static_cast<unsigned char>( c ) ) * 16777619u;
    return ( h ^ ( h >> 28 ) ) & 0x0FFFFFFFu;
}

std::string encodeRoute( const RouteRequest &request )
{
    int length = 0;
    for ( int i = 0; i < RouteLengthCount; ++i )
        if ( RouteLengths[i] == request.m_stages ) length = i;
    const uint32_t head = ( 1u << 5 ) | ( static_cast<uint32_t>( request.m_style ) << 3 ) | static_cast<uint32_t>( length );
    const uint32_t a = placeHash( request.m_from ), b = placeHash( request.m_to );
    // Written from the top: 6 + 28 + 28 + 8 = 70 bits, five to a symbol.
    std::string bits;
    auto        push = [&]( uint32_t v, int n )
    {
        for ( int i = n - 1; i >= 0; --i ) bits += static_cast<char>( ( v >> i ) & 1u );
    };
    push( head, 6 );
    push( a, 28 );
    push( b, 28 );
    push( checkOf( head, a, b ), 8 );
    std::string s;
    for ( int k = 0; k < RouteCodeSymbols; ++k )
    {
        int v = 0;
        for ( int i = 0; i < 5; ++i ) v = v * 2 + bits[static_cast<size_t>( k * 5 + i )];
        s += Alphabet[v];
        if ( k == 3 || k == 8 ) s += '-';
    }
    return s;
}

RouteCodeE decodeRoute( const std::string &code, RouteRequest &request )
{
    std::string bits;
    for ( char c : code )
    {
        if ( c == '-' || c == ' ' ) continue;
        c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
        if ( c == 'O' ) c = '0';
        if ( c == 'I' || c == 'L' ) c = '1';
        const char *at = c ? std::strchr( Alphabet, c ) : nullptr;
        if ( !at || bits.size() >= RouteCodeSymbols * 5 ) return RouteCodeE::NOT_A_CODE;
        for ( int i = 4; i >= 0; --i ) bits += static_cast<char>( ( ( at - Alphabet ) >> i ) & 1 );
    }
    if ( bits.size() != RouteCodeSymbols * 5 ) return RouteCodeE::NOT_A_CODE;
    size_t from = 0;
    auto   pop = [&]( int n )
    {
        uint32_t v = 0;
        for ( int i = 0; i < n; ++i ) v = v * 2 + static_cast<uint32_t>( bits[from++] );
        return v;
    };
    const uint32_t head = pop( 6 ), a = pop( 28 ), b = pop( 28 ), check = pop( 8 );
    const uint32_t style = ( head >> 3 ) & 3u, length = head & 7u;
    if ( check != checkOf( head, a, b ) || ( head >> 5 ) != 1u || style >= static_cast<uint32_t>( PlanStyleE::COUNT ) ||
         length >= RouteLengthCount )
        return RouteCodeE::NOT_A_CODE;
    const auto first = byHash().find( a ), second = byHash().find( b );
    if ( first == byHash().end() || second == byHash().end() ) return RouteCodeE::UNKNOWN_PLACE;
    request = { first->second, second->second, static_cast<PlanStyleE>( style ), RouteLengths[length] };
    return RouteCodeE::OK;
}

}   // namespace sunstreak
