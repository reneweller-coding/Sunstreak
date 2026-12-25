/**
 * @file Drives.cpp
 * @brief The "drives" lines of the data shapes and the mix of a place.
 * @author Rene Weller
 */
#include "Drives.h"

#include "Data.h"

#include <algorithm>
#include <cstdlib>

namespace sunstreak
{

namespace
{

/**
 * @brief A colour written RRGGBB.
 * @param[in]  word  the word
 * @param[out] col   the colour
 * @return false if it is none
 */
bool hexColor( const std::string &word, Color &col )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( word.c_str(), &end, 16 );
    if ( word.size() != 6 || !end || *end != 0 ) return false;
    col = Color{ static_cast<unsigned char>( ( v >> 16 ) & 255 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief A number that takes up the whole word.
 * @param[in]  word   the word
 * @param[out] value  the number
 * @return false if it is none
 */
bool wholeNumber( const std::string &word, float &value )
{
    char *end = nullptr;
    value = std::strtof( word.c_str(), &end );
    return !word.empty() && end && *end == 0;
}

}   // namespace

bool parseDrives( const std::string &line, DrivesRule &rule )
{
    rule = DrivesRule{};
    // What stands behind "in" is a list with commas (country names have spaces).
    std::string  head = line;
    const size_t in = ( " " + line ).find( " in " );
    if ( in != std::string::npos )
    {
        head = line.substr( 0, in == 0 ? 0 : in - 1 );
        const std::string list = line.substr( in + 3 );
        if ( whereWords( list ).empty() || !parseWhere( list, rule.m_in, "shapes", line ) ) return false;
        rule.m_hasIn = true;
    }
    const std::vector<std::string> w = splitLine( head, ' ' );
    if ( w.empty() || !wholeNumber( w[0], rule.m_share ) || !( rule.m_share > 0.0f && rule.m_share <= 100.0f ) )
        return false;
    for ( size_t i = 1; i < w.size(); ++i )
    {
        if ( w[i] == "city" )
            rule.m_where = DriveWhereE::CITY;
        else if ( w[i] == "country" )
            rule.m_where = DriveWhereE::COUNTRY;
        else if ( w[i] == "park" )
            rule.m_where = DriveWhereE::PARK;
        else if ( w[i] == "truck" )
            rule.m_truck = true;
        else if ( w[i] == "lorry" )
            rule.m_lorry = rule.m_truck = true;
        else if ( w[i] == "two-wheeler" )
            rule.m_twoWheeler = true;
        else if ( w[i] == "group" )
            rule.m_group = true;
        else if ( w[i] == "convoy" )
            rule.m_convoy = true;
        else if ( w[i] == "pace" && i + 1 < w.size() && wholeNumber( w[i + 1], rule.m_pace ) && rule.m_pace >= 0.2f &&
                  rule.m_pace <= 1.5f )
            ++i;
        else if ( w[i] == "paint" && i + 1 < w.size() )
        {
            for ( const std::string &word : splitLine( w[++i], ',' ) )
            {
                Color col{};
                if ( !hexColor( word, col ) ) return false;
                rule.m_paints.push_back( col );
            }
        }
        else if ( readWhen( w, i, rule.m_when ) != 1 )
            return false;
    }
    return true;
}

const std::vector<SignatureShape> &signatureShapes()
{
    static DataCache<std::vector<SignatureShape>> cache;
    whereReady();
    return cache.get(
        []
        {
            std::vector<SignatureShape> out;
            const auto                 &shapes = dataShapes();
            for ( size_t i = 0; i < shapes.size(); ++i )
            {
                SignatureShape s;
                s.m_shape = static_cast<int>( i );
                for ( const std::string &line : shapes[i].m_drives )
                {
                    DrivesRule rule;
                    if ( !parseDrives( line, rule ) ) continue;
                    if ( rule.m_pace > 0.0f ) s.m_pace = rule.m_pace;
                    s.m_truck = s.m_truck || rule.m_truck;
                    s.m_twoWheeler = s.m_twoWheeler || rule.m_twoWheeler;
                    s.m_group = s.m_group || rule.m_group;
                    s.m_lorry = s.m_lorry || rule.m_lorry;
                    if ( s.m_paints.empty() ) s.m_paints = rule.m_paints;
                    s.m_rules.push_back( std::move( rule ) );
                }
                if ( s.m_rules.empty() ) continue;
                for ( const std::string &home : shapes[i].m_homes )   // counted where the shapes are strewn
                    parseWhere( home.substr( 0, home.find( '|' ) ), s.m_homes );
                out.push_back( std::move( s ) );
            }
            return out;
        } );
}

namespace
{

/**
 * @brief The shapes of one kind that drive at a place, each with the share of its most particular line there.
 * @param[in] place    the place
 * @param[in] lorries  the lorries, or everything else
 * @param[in] timed    the lines that hold only at their time instead of the others
 * @param[in] moment   for those: the moment they must hold at (nullptr: any)
 * @return the picks, not scaled
 */
std::vector<SignaturePick> picksAt( const DrivePlace &place, bool lorries, bool timed = false,
                                    const Moment *moment = nullptr )
{
    std::vector<SignaturePick> picks;
    const auto                &all = signatureShapes();
    for ( size_t i = 0; i < all.size(); ++i )
    {
        const SignatureShape &s = all[i];
        if ( s.m_lorry != lorries ) continue;
        if ( !whereFits( s.m_homes, place.m_is ) ) continue;
        int   best = -1;
        float share = 0.0f;
        for ( const DrivesRule &r : s.m_rules )
        {
            if ( r.m_convoy || r.m_when.any() != timed || ( moment && !holds( r.m_when, *moment ) ) ) continue;
            // A park has its visitors' lines and no others; elsewhere those do not count.
            if ( ( r.m_where == DriveWhereE::PARK ) != place.m_park ) continue;
            if ( ( r.m_where == DriveWhereE::CITY || r.m_where == DriveWhereE::COUNTRY ) &&
                 ( r.m_where == DriveWhereE::CITY ) != place.m_town )
                continue;
            // Above a line without "in" (0) comes any that names the place; one that names others is out (-1).
            const int fits = r.m_hasIn ? whereRank( r.m_in, place.m_is ) : 0;
            const int rank = !r.m_hasIn ? 0 : fits > 0 ? fits : -1;
            if ( rank > best )
            {
                best = rank;
                share = r.m_share;
            }
        }
        if ( best < 0 ) continue;
        picks.push_back( { static_cast<int>( i ), share } );
    }
    return picks;
}

}   // namespace

std::vector<SignaturePick> lorryMix( const DrivePlace &place )
{
    return picksAt( place, true );
}

std::vector<SignaturePick> signatureMix( const DrivePlace &place )
{
    std::vector<SignaturePick> picks = picksAt( place, false );
    float                      sum = 0.0f;
    for ( const SignaturePick &p : picks ) sum += p.m_share;
    if ( place.m_park && sum > 0.0f )
        for ( SignaturePick &p : picks ) p.m_share *= ParkShare / sum;
    else if ( sum > SignatureMost )
        for ( SignaturePick &p : picks ) p.m_share *= SignatureMost / sum;
    return picks;
}

std::vector<SignaturePick> timedMix( const DrivePlace &place, const Moment &moment )
{
    std::vector<SignaturePick> picks = picksAt( place, false, true, &moment );
    float                      sum = 0.0f;
    for ( const SignaturePick &p : picks ) sum += p.m_share;
    if ( sum > TimedMost )
        for ( SignaturePick &p : picks ) p.m_share *= TimedMost / sum;
    return picks;
}

std::vector<int> timedShapes( const DrivePlace &place )
{
    std::vector<int> out;
    for ( const SignaturePick &p : picksAt( place, false, true ) ) out.push_back( p.m_signature );
    return out;
}

}   // namespace sunstreak
