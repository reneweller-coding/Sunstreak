/**
 * @file Waterfront.cpp
 * @brief Reads data/waterfronts.txt and builds the water side of a town.
 * @author Rene Weller
 */
#include "Waterfront.h"

#include "Data.h"
#include "MathUtil.h"
#include "People.h"
#include "Round.h"
#include "StreetBake.h"
#include "Upkeep.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

/** @brief The names of the kinds in the file, in the order of FrontE. */
constexpr const char *FrontNames[] = { "promenade", "canal", "lagoon", "malecon", "riverside", "harbour" };
static_assert( std::size( FrontNames ) == static_cast<size_t>( FrontE::COUNT ) );

/** @brief The names of the railings in the file, in the order of RailE. */
constexpr const char *RailNames[] = { "none", "balustrade", "painted", "iron", "seawall", "parapet" };

/** @brief The trees a line may name. */
constexpr std::pair<const char *, TreeE> TreeNames[] = {
    { "plane", TreeE::PLANE },   { "linden", TreeE::LINDEN },       { "palm", TreeE::PALM },
    { "banyan", TreeE::BANYAN }, { "neem", TreeE::NEEM },           { "cypress", TreeE::CYPRESS },
    { "citrus", TreeE::CITRUS }, { "jacaranda", TreeE::JACARANDA }, { "cherry", TreeE::CHERRY },
    { "ginkgo", TreeE::GINKGO }, { "maple", TreeE::MAPLE },
};

/**
 * @brief What a kind looks like before the line's words.
 * @param[in] kind  the kind
 * @return its look
 */
FrontLook kindLook( FrontE kind )
{
    FrontLook l;
    l.m_kind = kind;
    switch ( kind )
    {
    case FrontE::PROMENADE:
        l.m_tree = static_cast<int>( TreeE::PALM );
        break;
    case FrontE::CANAL:
        l.m_rail = RailE::IRON;
        l.m_width = 5.0f;
        l.m_canal = 26.0f;
        l.m_wall = Color{ 142, 76, 58, 255 };
        l.m_coping = Color{ 168, 164, 156, 255 };
        l.m_paint = Color{ 34, 40, 40, 255 };
        l.m_tree = static_cast<int>( TreeE::LINDEN );
        break;
    case FrontE::LAGOON:
        l.m_rail = RailE::NONE;
        l.m_width = 5.5f;
        l.m_wall = Color{ 206, 198, 182, 255 };
        l.m_coping = Color{ 236, 232, 222, 255 };
        break;
    case FrontE::MALECON:
        l.m_rail = RailE::SEAWALL;
        l.m_width = 5.5f;
        l.m_wall = Color{ 170, 160, 144, 255 };
        l.m_coping = Color{ 196, 186, 170, 255 };
        break;
    case FrontE::RIVERSIDE:
        l.m_rail = RailE::PARAPET;
        l.m_width = 6.0f;
        l.m_tree = static_cast<int>( TreeE::PLANE );
        break;
    default:
        l.m_rail = RailE::NONE;
        l.m_width = 6.0f;
        l.m_wall = Color{ 128, 122, 112, 255 };
        l.m_coping = Color{ 170, 164, 152, 255 };
        break;
    }
    return l;
}

/** @brief A line of the file: what it says and where it holds. */
struct FrontLine
{
    LifeScene m_where;   ///< where
    FrontLook m_look;    ///< what
};

/** @brief All that is worked out from the file. */
struct Fronts
{
    std::unordered_map<const BiomeDef *, std::pair<FrontLook, int>> m_places;       ///< the places' waterfronts
    int                                                             m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads a colour written as RRGGBB.
 * @param[in]  text  the word
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readHex( const std::string &text, Color &out )
{
    if ( text.size() != 6 || text.find_first_not_of( "0123456789ABCDEFabcdef" ) != std::string::npos ) return false;
    const unsigned long v = std::strtoul( text.c_str(), nullptr, 16 );
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief Reads one word of a line: rail=, tree=, width=, canal=, wall=, coping=, paint=, boats=A,B, beach, tetrapods.
 * @param[in]     word  the word
 * @param[in,out] look  what it changes
 * @return false if it is wrong
 */
bool readWord( const std::string &word, FrontLook &look )
{
    if ( word == "beach" ) return look.m_beach = true;
    if ( word == "tetrapods" ) return look.m_tetrapods = true;
    const size_t eq = word.find( '=' );
    if ( eq == std::string::npos ) return false;
    const std::string key = word.substr( 0, eq ), value = word.substr( eq + 1 );
    if ( key == "rail" )
    {
        const auto it = std::find_if( std::begin( RailNames ), std::end( RailNames ),
                                      [&]( const char *n ) { return value == n; } );
        if ( it == std::end( RailNames ) ) return false;
        look.m_rail = static_cast<RailE>( it - std::begin( RailNames ) );
        return true;
    }
    if ( key == "tree" )
    {
        if ( value == "none" )
        {
            look.m_tree = -1;
            return true;
        }
        for ( const auto &t : TreeNames )
            if ( value == t.first )
            {
                look.m_tree = static_cast<int>( t.second );
                return true;
            }
        return false;
    }
    if ( key == "width" )
    {
        look.m_width = std::strtof( value.c_str(), nullptr );
        return look.m_width >= 4.5f && look.m_width <= 9.0f;
    }
    if ( key == "canal" )
    {
        look.m_canal = std::strtof( value.c_str(), nullptr );
        return look.m_canal >= 18.0f && look.m_canal <= 36.0f;
    }
    if ( key == "wall" ) return readHex( value, look.m_wall );
    if ( key == "coping" ) return readHex( value, look.m_coping );
    if ( key == "paint" ) return readHex( value, look.m_paint );
    if ( key == "boats" )
    {
        look.m_boats.clear();
        if ( value == "none" ) return true;
        for ( const std::string &name : splitLine( value, ',' ) )
        {
            const int shape = landmarkByName( name );
            if ( shape < 0 ) return false;
            look.m_boats.push_back( shape );
        }
        return true;
    }
    return false;
}

/**
 * @brief Reads one line: WHERE | kind | words.
 * @param[in]  line  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, FrontLine &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() < 2 || f.size() > 3 || !lifeParseWhere( f[0], out.m_where, "waterfronts.txt", line ) ) return false;
    const auto kind = std::find_if( std::begin( FrontNames ), std::end( FrontNames ),
                                    [&]( const char *n ) { return f[1] == n; } );
    if ( kind == std::end( FrontNames ) ) return false;
    out.m_look = kindLook( static_cast<FrontE>( kind - std::begin( FrontNames ) ) );
    if ( f.size() > 2 )
        for ( const std::string &word : splitLine( f[2], ' ' ) )
            if ( !word.empty() && !readWord( word, out.m_look ) ) return false;
    return true;
}

/**
 * @brief The file, read once and again after the data was reloaded.
 * @return what it says
 */
const Fronts &fronts()
{
    static DataCache<Fronts> cache;
    return cache.get(
        []
        {
            Fronts                 out;
            std::vector<FrontLine> lines;
            for ( const std::string &line : dataLines( dataText( "waterfronts.txt" ) ) )
            {
                FrontLine p;
                if ( readLine( line, p ) )
                    lines.push_back( std::move( p ) );
                else
                    ++out.m_errors;
            }
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
                if ( !place.m_country ) continue;
                LifeContext ctx;
                lifeHere( ctx, place );
                ctx.m_climate = place.m_climate;
                ctx.m_altitude = place.m_altitude;
                int best = 0;
                for ( const FrontLine &p : lines )
                {
                    const int fits = lifeParticular( p.m_where, ctx );
                    if ( fits <= best ) continue;
                    best = fits;
                    out.m_places[&place] = { p.m_look, fits };
                }
            }
            return out;
        } );
}

/**
 * @brief Builds one segment: its parts.
 */
struct Builder
{
    const FrontSite &m_s;     ///< the segment
    FrontOut        &m_o;     ///< the meshes
    const FrontLook &m_l;     ///< the look
    float            m_w;     ///< the pavement's width

    /**
     * @brief A number of this segment and side.
     * @param[in] salt  which one
     * @return 0..1
     */
    float roll( uint64_t salt ) const
    {
        return hashFloat( m_s.m_seed + salt * 7919 + ( m_s.m_side > 0.0f ), static_cast<uint64_t>( m_s.m_j ) );
    }

    /**
     * @brief Whether this segment is every n-th one.
     * @param[in] n  how many apart
     * @param[in] k  which of them
     * @return true if it is
     */
    bool every( long n, long k = 0 ) const
    {
        return ( m_s.m_j + ( m_s.m_side > 0.0f ? 0 : n / 2 ) ) % n == k;
    }

    /**
     * @brief A point (FrontSite::m_at).
     * @param[in] t     share of the way to the next segment
     * @param[in] away  metres beyond the road's edge
     * @param[in] y     metres above the road
     * @return the point
     */
    Vector3 at( float t, float away, float y ) const { return m_s.m_at( t, away, y ); }

    /**
     * @brief The yaw of a model whose front (+z) points at the road.
     * @return the yaw
     */
    float yawToRoad() const
    {
        const float a = m_s.m_heading + Tau * 0.25f;
        return Vector3DotProduct( headingForward( a ), m_s.m_out ) < 0.0f ? a : m_s.m_heading - Tau * 0.25f;
    }

    /**
     * @brief A strip along the segment from one edge to another.
     * @param[in,out] m   the mesh
     * @param[in]     a0  one edge: metres beyond the road's edge
     * @param[in]     y0  and above the road
     * @param[in]     a1  the other edge
     * @param[in]     y1  and its height
     * @param[in]     col the colour
     * @param[in]     t0  where along the segment it begins
     * @param[in]     t1  and ends
     */
    void strip( MeshBuilder &m, float a0, float y0, float a1, float y1, Color col, float t0 = 0.0f, float t1 = 1.0f ) const
    {
        m.quad( at( t0, a0, y0 ), at( t0, a1, y1 ), at( t1, a1, y1 ), at( t1, a0, y0 ), col );
    }

    /**
     * @brief A bar along the segment: its two sides and its top.
     * @param[in,out] m     the mesh
     * @param[in]     t0    where along the segment it begins
     * @param[in]     t1    and ends
     * @param[in]     a0    near side: metres beyond the road's edge
     * @param[in]     a1    far side
     * @param[in]     y0    foot
     * @param[in]     y1    top
     * @param[in]     col   the colour
     * @param[in]     ends  close its ends too
     */
    void bar( MeshBuilder &m, float t0, float t1, float a0, float a1, float y0, float y1, Color col, bool ends = false ) const
    {
        strip( m, a0, y0, a0, y1, scaleColor( col, 0.9f ), t0, t1 );
        strip( m, a0, y1, a1, y1, scaleColor( col, 1.08f ), t0, t1 );
        strip( m, a1, y1, a1, y0, scaleColor( col, 0.8f ), t0, t1 );
        if ( !ends ) return;
        for ( float t : { t0, t1 } )
            m.quad( at( t, a0, y0 ), at( t, a1, y0 ), at( t, a1, y1 ), at( t, a0, y1 ), col );
    }

    /**
     * @brief A small box at a point of the segment.
     * @param[in,out] m     the mesh
     * @param[in]     t     where along the segment
     * @param[in]     away  metres beyond the road's edge
     * @param[in]     y0    foot
     * @param[in]     y1    top
     * @param[in]     ha    half size across
     * @param[in]     hl    half size along
     * @param[in]     col   the colour
     */
    void block( MeshBuilder &m, float t, float away, float y0, float y1, float ha, float hl, Color col ) const
    {
        const float dt = hl / SegmentLength;
        bar( m, t - dt, t + dt, away - ha, away + ha, y0, y1, col, true );
    }

    /**
     * @brief A person at a point.
     * @param[in] t      where along the segment
     * @param[in] away   metres beyond the road's edge
     * @param[in] y      height
     * @param[in] theta  the way they face (0 along the road, a quarter turn away from it)
     * @param[in] doing  what they do
     * @param[in] salt   which person
     */
    void person( float t, float away, float y, float theta, LifeDoingE doing, uint64_t salt ) const
    {
        LifeSite site;
        site.m_ground = [this, t, away, y]( float u, float v ) { return at( t + u / SegmentLength, away + v, y ); };
        site.m_forward = m_s.m_forward;
        site.m_outward = m_s.m_out;
        site.m_ctx = m_s.m_ctx;
        site.m_fromRoad = away;   // far out on the water a lighter figure does
        lifePerson( site, m_o.m_life, hash64( m_s.m_seed + salt * 131 + static_cast<uint64_t>( m_s.m_j ) ), theta,
                    doing );
    }

    /** @brief The wall under the pavement's edge, down into the water, and its top course. */
    void wall() const
    {
        const float low = m_s.m_water - 0.8f;
        strip( m_o.m_ground, m_w, -0.02f, m_w, low, m_l.m_wall );
        bar( m_o.m_ground, 0.0f, 1.0f, m_w - 0.3f, m_w + 0.12f, -0.05f, 0.19f, m_l.m_coping );
        // A dark, wet foot at the water.
        strip( m_o.m_ground, m_w + 0.02f, m_s.m_water + 0.35f, m_w + 0.02f, m_s.m_water - 0.2f,
               scaleColor( m_l.m_wall, 0.55f ) );
    }

    /** @brief What guards the edge. */
    void rail() const
    {
        MeshBuilder &n = m_o.m_near, &f = m_o.m_far;
        const Color  paint = m_l.m_paint;
        const float  a = m_w - 0.25f;
        switch ( m_l.m_rail )
        {
        case RailE::BALUSTRADE:
            bar( n, 0.0f, 1.0f, a - 0.12f, a + 0.12f, 0.9f, 1.02f, m_l.m_coping );
            bar( f, 0.0f, 1.0f, a - 0.12f, a + 0.12f, 0.75f, 1.02f, m_l.m_coping );
            for ( int k = 0; k < 8; ++k )
                n.cylinder( at( ( static_cast<float>( k ) + 0.5f ) / 8.0f, a, 0.18f ), 0.11f, 0.07f, 0.74f, 4,
                            m_l.m_coping );
            block( n, 0.02f, a, 0.18f, 1.08f, 0.16f, 0.16f, m_l.m_coping );
            break;
        case RailE::PAINTED:
            for ( float y : { 0.62f, 1.0f } ) bar( n, 0.0f, 1.0f, a - 0.03f, a + 0.03f, y, y + 0.06f, paint );
            bar( f, 0.0f, 1.0f, a - 0.03f, a + 0.03f, 0.95f, 1.05f, paint );
            for ( int k = 0; k < 3; ++k )
                n.cylinder( at( ( static_cast<float>( k ) + 0.2f ) / 3.0f, a, 0.15f ), 0.05f, 0.05f, 0.92f, 4, paint );
            break;
        case RailE::IRON:
            for ( int k = 0; k < 3; ++k )
            {
                const float t = ( static_cast<float>( k ) + 0.5f ) / 3.0f;
                n.cylinder( at( t, a, 0.15f ), 0.09f, 0.06f, 0.8f, 5, paint );
                n.cylinder( at( t, a, 0.95f ), 0.11f, 0.0f, 0.1f, 5, paint );
            }
            bar( n, 0.0f, 1.0f, a - 0.02f, a + 0.02f, 0.68f, 0.73f, paint );
            break;
        case RailE::SEAWALL:
            bar( m_o.m_ground, 0.0f, 1.0f, m_w - 0.65f, m_w + 0.1f, 0.12f, 0.68f, m_l.m_coping );
            break;
        case RailE::PARAPET:
            bar( n, 0.0f, 1.0f, a - 0.18f, a + 0.14f, 0.15f, 0.72f, m_l.m_wall );
            bar( n, 0.0f, 1.0f, a - 0.24f, a + 0.2f, 0.72f, 0.84f, m_l.m_coping );
            bar( f, 0.0f, 1.0f, a - 0.2f, a + 0.16f, 0.15f, 0.84f, m_l.m_wall );
            break;
        default:
            break;
        }
    }

    /** @brief A bollard or two and a tyre hung on the wall. */
    void quayIron() const
    {
        const Color iron = { 40, 40, 44, 255 };
        m_o.m_near.cylinder( at( 0.3f, m_w - 0.55f, 0.15f ), 0.2f, 0.14f, 0.45f, 7, iron );
        m_o.m_near.cylinder( at( 0.3f, m_w - 0.55f, 0.6f ), 0.2f, 0.06f, 0.1f, 7, iron );
        const Vector3 c = at( 0.75f, m_w + 0.22f, std::max( m_s.m_water + 0.6f, -1.2f ) );
        for ( int k = 0; k < 8; ++k )
        {
            const float a0 = Tau * static_cast<float>( k ) / 8.0f, a1 = Tau * static_cast<float>( k + 1 ) / 8.0f;
            auto        ring = [&]( float a, float r )
            {
                return Vector3{ c.x + m_s.m_forward.x * r * std::cos( a ), c.y + r * std::sin( a ),
                                c.z + m_s.m_forward.z * r * std::cos( a ) };
            };
            m_o.m_near.quad( ring( a0, 0.28f ), ring( a0, 0.55f ), ring( a1, 0.55f ), ring( a1, 0.28f ),
                             Color{ 26, 26, 28, 255 } );
        }
    }

    /** @brief Crates, barrels and a heap of net on the quay. */
    void cargo() const
    {
        MeshBuilder &n = m_o.m_near;
        const float  a = m_w - 1.2f;
        block( n, 0.2f, a, 0.15f, 0.65f, 0.35f, 0.4f, Color{ 150, 112, 66, 255 } );
        block( n, 0.2f, a, 0.65f, 1.05f, 0.3f, 0.3f, Color{ 62, 110, 150, 255 } );
        block( n, 0.38f, a + 0.1f, 0.15f, 0.55f, 0.3f, 0.35f, Color{ 172, 134, 84, 255 } );
        n.cylinder( at( 0.55f, a, 0.15f ), 0.3f, 0.3f, 0.8f, 8, Color{ 130, 60, 44, 255 } );
        n.blob( at( 0.75f, a, 0.28f ), Vector3{ 0.75f, 0.3f, 0.75f }, Color{ 70, 104, 92, 255 },
                static_cast<unsigned>( m_s.m_j ), 0.35f );
        for ( int k = 0; k < 4; ++k )
            n.blob( at( 0.68f + 0.04f * static_cast<float>( k ), a - 0.35f + 0.25f * static_cast<float>( k ), 0.48f ),
                    Vector3{ 0.11f, 0.11f, 0.11f }, Color{ 226, 130, 40, 255 }, 2u, 0.0f );
    }

    /**
     * @brief A bench facing the water, sometimes with someone on it.
     * @param[in] t  where along the segment
     */
    void bench( float t ) const
    {
        const float a = m_w - 1.25f;
        const Color wood = { 138, 100, 62, 255 }, iron = { 50, 52, 56, 255 };
        block( m_o.m_near, t, a, 0.53f, 0.6f, 0.22f, 0.85f, wood );
        block( m_o.m_near, t, a - 0.24f, 0.7f, 1.02f, 0.03f, 0.85f, wood );
        for ( float d : { -0.14f, 0.14f } ) block( m_o.m_near, t + d, a, 0.15f, 0.53f, 0.18f, 0.04f, iron );
        if ( roll( 31 ) < 0.45f ) person( t, a, 0.15f, Tau * 0.25f, LifeDoingE::SITS, 32 );
    }

    /** @brief A kiosk with a striped awning. */
    void kiosk() const
    {
        const float a = m_w - 2.1f;
        const Color body = roll( 41 ) < 0.5f ? Color{ 52, 108, 84, 255 } : Color{ 170, 60, 50, 255 };
        block( m_o.m_near, 0.5f, a, 0.15f, 1.15f, 0.75f, 0.9f, body );
        block( m_o.m_near, 0.5f, a, 1.15f, 2.2f, 0.7f, 0.85f, Color{ 232, 226, 210, 255 } );
        block( m_o.m_near, 0.5f, a, 2.2f, 2.45f, 1.05f, 1.2f, body );
        block( m_o.m_far, 0.5f, a, 0.15f, 2.45f, 0.8f, 0.95f, body );
        person( 0.5f, a + 1.25f, 0.15f, -Tau * 0.25f, LifeDoingE::STANDS, 42 );
    }

    /** @brief Bicycles leaning along the iron posts. */
    void bikes() const
    {
        static const Color paints[4] = { { 30, 30, 34, 255 }, { 160, 40, 36, 255 }, { 36, 82, 120, 255 },
                                         { 60, 110, 80, 255 } };
        for ( int i = 0; i < 2; ++i )
        {
            const float t = 0.2f + 0.42f * static_cast<float>( i ), a = m_w - 0.55f, dt = 0.55f / SegmentLength;
            const Color c = paints[static_cast<size_t>( roll( 51 + static_cast<uint64_t>( i ) ) * 3.99f )];
            auto        wheel = [&]( float tt )
            {
                const Vector3 m = at( tt, a, 0.48f );
                ringOf( m_o.m_near, m, Vector3Normalize( { m_s.m_forward.x, 0.0f, m_s.m_forward.z } ), { 0.0f, 1.0f, 0.0f }, 0.32f,
                        0.025f, 18, 4, Color{ 24, 24, 26, 255 } );
                for ( int k = 0; k < 4; ++k )
                {
                    const float   an = PI * 0.25f * static_cast<float>( k );
                    const Vector3 d{ m_s.m_forward.x * 0.31f * std::cos( an ), 0.31f * std::sin( an ),
                                     m_s.m_forward.z * 0.31f * std::cos( an ) };
                    roundRod( m_o.m_near, Vector3Subtract( m, d ), Vector3Add( m, d ), 0.006f, 3, Color{ 190, 190, 196, 255 }, {}, false );
                }
                return m;
            };
            const Vector3 back = wheel( t ), front = wheel( t + 2.0f * dt );
            const Vector3 seat = at( t + 0.7f * dt, a, 0.88f ), head = at( t + 1.7f * dt, a, 0.92f ),
                          crank = at( t + 0.9f * dt, a, 0.46f );
            for ( const auto &[p, q] : { std::pair{ back, seat }, std::pair{ seat, head }, std::pair{ head, crank },
                                         std::pair{ crank, back }, std::pair{ crank, seat }, std::pair{ head, front } } )
                roundRod( m_o.m_near, p, q, 0.025f, 6, c, {}, false );
        }
    }

    /** @brief A tree of the pavement (a palm is the scattered props' one). */
    void tree() const
    {
        const uint64_t h = hash64( m_s.m_seed + 977 + static_cast<uint64_t>( m_s.m_j ) * 2 + ( m_s.m_side > 0.0f ) );
        const Vector3  foot = at( 0.5f, m_w - 1.0f, 0.1f );
        const float    yaw = static_cast<float>( h % 628 ) * 0.01f;
        const TreeE    species = static_cast<TreeE>( m_l.m_tree );
        SeasonLook     look = m_s.m_season;
        if ( species == TreeE::PALM )
        {
            look.m_autumn = look.m_bare = look.m_spring = 0.0f;
            m_o.m_near.append( m_o.m_models.propRound( PropKindE::PALM, h >> 40 ), foot, yaw, 0.8f, 1.0f,
                               m_o.m_models.keys( PropKindE::PALM ), &look );
            m_o.m_far.append( m_o.m_models.propFar( PropKindE::PALM, h >> 40 ), foot, yaw, 0.8f, 1.0f,
                              m_o.m_models.keys( PropKindE::PALM ), &look );
            return;
        }
        if ( m_s.m_rule ) appendStreetTree( m_o.m_near, m_o.m_far, species, h, m_s.m_month, *m_s.m_rule, look, foot, yaw, 0.85f, 1.0f );
    }

    /**
     * @brief A shape of the data afloat.
     * @param[in] shape  LANDMARK variant
     * @param[in] away   its middle, metres beyond the road's edge
     * @param[in] t      where along the segment
     * @param[in] turn   turned from the road's heading by so much
     * @param[in] dy     above the water
     * @param[in] pick   varies its brightness
     */
    void afloat( int shape, float away, float t, float turn, float dy, uint64_t pick ) const
    {
        const MeshBuilder &full = m_o.m_models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) );
        const Vector3      pos = at( t, away, m_s.m_water + dy );
        const float        yaw = m_s.m_heading + turn;
        const float        bright = 0.9f + 0.2f * static_cast<float>( pick % 100 ) / 100.0f;
        m_o.m_near.append( full, pos, yaw, 1.0f, bright, nullptr, &m_s.m_season );
        // From afar a plain hull of its colour will do.
        Vector3 lo{}, hi{};
        if ( !full.bounds( lo, hi ) ) return;
        const float   hx = 0.4f * ( hi.x - lo.x ), hz = 0.45f * ( hi.z - lo.z ), h = std::min( 1.2f, 0.4f * hi.y );
        const Vector3 f = headingForward( yaw ), r = headingRight( yaw );
        auto          corner = [&]( float x, float z, float y )
        { return Vector3{ pos.x + r.x * x + f.x * z, pos.y + y, pos.z + r.z * x + f.z * z }; };
        const Color hull = { 96, 82, 74, 255 };
        for ( float side : { -1.0f, 1.0f } )
            m_o.m_far.quad( corner( side * hx, -hz, 0.0f ), corner( side * hx, hz, 0.0f ), corner( side * hx, hz, h ),
                            corner( side * hx, -hz, h ), hull );
        m_o.m_far.quad( corner( -hx, -hz, h ), corner( -hx, hz, h ), corner( hx, hz, h ), corner( hx, -hz, h ),
                        scaleColor( hull, 1.3f ) );
    }

    /**
     * @brief How far a shape reaches to the sides of its own.
     * @param[in] shape  LANDMARK variant
     * @return its half width (m)
     */
    float halfWidth( int shape ) const
    {
        Vector3 lo{}, hi{};
        if ( !m_o.m_models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ).bounds( lo, hi ) ) return 1.5f;
        return std::max( -lo.x, hi.x );
    }

    /**
     * @brief Boats moored along the wall.
     * @param[in] n  one in so many segments
     */
    void boats( long n ) const
    {
        if ( m_l.m_boats.empty() || !every( n, n / 3 ) || roll( 61 ) < 0.15f ) return;
        const uint64_t h = hash64( m_s.m_seed + 63 + static_cast<uint64_t>( m_s.m_j ) * 2 + ( m_s.m_side > 0.0f ) );
        const int      shape = m_l.m_boats[h % m_l.m_boats.size()];
        // In a canal most lie at the far wall, where the driver sees them over the near one.
        const float away = m_l.m_canal > 0.0f && ( h >> 40 ) % 3 ? m_w + m_l.m_canal - halfWidth( shape ) - 0.3f
                                                                 : m_w + halfWidth( shape ) + 0.9f;
        afloat( shape, away, 0.5f, ( h >> 8 ) & 1 ? Tau * 0.5f : 0.0f, 0.0f, h >> 16 );
    }

    /** @brief Stairs down the wall to the water. */
    void stairs() const
    {
        const float depth = -m_s.m_water + 0.3f;
        const int   steps = 7;
        for ( int i = 0; i < steps; ++i )
        {
            const float top = 0.1f - depth * static_cast<float>( i + 1 ) / static_cast<float>( steps );
            const float t = 0.1f + 0.8f * static_cast<float>( i ) / static_cast<float>( steps );
            bar( m_o.m_near, t, t + 0.8f / steps, m_w, m_w + 1.3f, m_s.m_water - 0.6f, top,
                 scaleColor( m_l.m_coping, i % 2 ? 0.9f : 1.0f ), true );
        }
    }

    /**
     * @brief One of the lagoon's striped mooring poles.
     * @param[in] t       where along the segment
     * @param[in] away    metres beyond the road's edge
     * @param[in] stripe  its colour beside white
     */
    void pole( float t, float away, Color stripe ) const
    {
        for ( int k = 0; k < 6; ++k )
        {
            const float y = m_s.m_water - 0.5f + 0.55f * static_cast<float>( k );
            m_o.m_near.cylinder( at( t, away, y ), 0.13f, 0.13f, 0.55f, 6,
                                 k % 2 ? stripe : Color{ 240, 236, 226, 255 } );
        }
        m_o.m_near.cylinder( at( t, away, m_s.m_water + 2.8f ), 0.17f, 0.0f, 0.2f, 6, Color{ 214, 170, 70, 255 } );
        
    }

    /** @brief The sand below a promenade, and now and then an umbrella on it. */
    void beach() const
    {
        const Color sand = { 222, 198, 148, 255 };
        strip( m_o.m_ground, m_w, m_s.m_water + 0.9f, m_w + 9.0f, m_s.m_water + 0.25f, sand );
        strip( m_o.m_ground, m_w + 9.0f, m_s.m_water + 0.25f, m_w + 14.0f, m_s.m_water - 0.4f, scaleColor( sand, 0.8f ) );
        strip( m_o.m_ground, m_w + 10.4f, m_s.m_water + 0.14f, m_w + 11.8f, m_s.m_water + 0.04f,
               Color{ 244, 248, 250, 255 } );
        if ( !every( 4, 1 ) || roll( 71 ) < 0.3f ) return;
        const float   a = m_w + 2.5f + 4.0f * roll( 72 ), y = m_s.m_water + 0.7f;
        const Color   cloth = roll( 73 ) < 0.5f ? Color{ 214, 70, 56, 255 } : Color{ 48, 110, 180, 255 };
        m_o.m_near.cylinder( at( 0.5f, a, y - 0.2f ), 0.04f, 0.04f, 1.9f, 4, Color{ 230, 230, 230, 255 } );
        m_o.m_near.cylinder( at( 0.5f, a, y + 1.45f ), 1.15f, 0.05f, 0.45f, 8, cloth );
        m_o.m_far.cylinder( at( 0.5f, a, y + 1.45f ), 1.15f, 0.05f, 0.45f, 4, cloth );
        block( m_o.m_near, 0.75f, a + 0.3f, y - 0.1f, y + 0.02f, 0.9f, 0.45f, Color{ 240, 230, 200, 255 } );
    }

    /**
     * @brief A plain house of the far quay in the town's own colours: where none of its shapes is light enough, and from
     *        afar. In Europe and America its gable faces the water, elsewhere the eaves.
     * @param[in,out] m      the mesh (the near one gets windows)
     * @param[in]     front  its front, metres beyond the road's edge
     * @param[in]     t0     where along the segment it begins
     * @param[in]     t1     and ends
     * @param[in]     h      its number
     */
    void plainHouse( MeshBuilder &m, float front, float t0, float t1, uint64_t h ) const
    {
        static const Color walls[5] = { { 170, 90, 68, 255 }, { 214, 190, 146, 255 }, { 132, 72, 60, 255 },
                                        { 226, 218, 200, 255 }, { 120, 140, 150, 255 } };
        const BuildingStyle *own = m_s.m_houses;
        const Color wall = own && !own->m_walls.empty() ? own->m_walls[( h >> 8 ) % own->m_walls.size()] : walls[h % 5];
        const Color roof = own && !own->m_roofs.empty() ? own->m_roofs[( h >> 16 ) % own->m_roofs.size()]
                                                        : Color{ 94, 62, 54, 255 };
        const float high = 7.0f + static_cast<float>( ( h >> 8 ) % 4 ), back = front + 7.0f, tm = 0.5f * ( t0 + t1 );
        strip( m, front, 0.0f, front, high, wall, t0, t1 );
        const FleetE fleet = countryInfo( m_s.m_rule ? m_s.m_rule->m_country : nullptr ).m_fleet;
        if ( fleet == FleetE::EUROPE || fleet == FleetE::NORTH_AMERICA || fleet == FleetE::BRITISH ||
             fleet == FleetE::EASTERN )
        {
            m.tri( at( t0, front, high ), at( tm, front, high + 2.4f ), at( t1, front, high ), wall );
            m.quad( at( t0, front, high ), at( t0, back, high ), at( tm, back, high + 2.4f ), at( tm, front, high + 2.4f ),
                    roof );
            m.quad( at( tm, front, high + 2.4f ), at( tm, back, high + 2.4f ), at( t1, back, high ), at( t1, front, high ),
                    roof );
        }
        else
        {   // The eaves stand out over the wall, the ridge runs along the water.
            const float ridge = front + 3.5f;
            m.quad( at( t0, front - 0.5f, high - 0.15f ), at( t0, ridge, high + 2.0f ), at( t1, ridge, high + 2.0f ),
                    at( t1, front - 0.5f, high - 0.15f ), roof );
            m.tri( at( t0, front, high ), at( t0, ridge, high + 2.0f ), at( t0, back, high ), wall );
            m.tri( at( t1, front, high ), at( t1, back, high ), at( t1, ridge, high + 2.0f ), wall );
        }
        if ( &m != &m_o.m_near ) return;
        for ( float y = 0.9f; y + 1.6f < high; y += 2.6f )
            for ( int k = 0; k < 3; ++k )
            {
                const float u = t0 + ( t1 - t0 ) * ( 0.12f + 0.3f * static_cast<float>( k ) );
                strip( m, front - 0.04f, y, front - 0.04f, y + 1.5f, Color{ 56, 70, 90, 255 }, u,
                       u + ( t1 - t0 ) * 0.16f );
            }
    }

    /** @brief Beyond a canal: the second quay, its trees and its closed row of houses; now and then a bridge across. */
    void farQuay() const
    {
        const float far = m_w + m_l.m_canal, low = m_s.m_water - 0.8f;
        strip( m_o.m_ground, far, 0.19f, far, low, scaleColor( m_l.m_wall, 0.92f ) );
        strip( m_o.m_ground, far - 0.1f, 0.19f, far + 0.45f, 0.19f, m_l.m_coping );
        strip( m_o.m_ground, far + 0.45f, 0.17f, far + 4.0f, 0.17f, m_s.m_paving );
        if ( every( 5, 2 ) && m_l.m_tree >= 0 )
        {
            const uint64_t h = hash64( m_s.m_seed + 131 + static_cast<uint64_t>( m_s.m_j ) );
            const TreeE    species = static_cast<TreeE>( m_l.m_tree );
            if ( species != TreeE::PALM && m_s.m_rule )
            {
                MeshBuilder unused;   // (across the water only the light copy is seen)
                appendStreetTree( unused, m_o.m_near, species, h, m_s.m_month, *m_s.m_rule, m_s.m_season, at( 0.5f, far + 1.4f, 0.1f ),
                                  0.0f, 0.85f, 1.0f );
            }
        }
        const float front = far + 4.2f;
        const long  lot = m_s.m_houses && m_s.m_houses->m_lot > 0 ? m_s.m_houses->m_lot : 2;
        if ( m_s.m_j % lot != lot / 2 ) return;
        const uint64_t h = hash64( m_s.m_seed + 6 + static_cast<uint64_t>( m_s.m_j ) * 2 + ( m_s.m_side > 0.0f ) );
        const float    tc = lot % 2 ? 0.5f : 0.0f, half = 0.5f * static_cast<float>( lot );
        if ( m_s.m_houses )
        {
            const int          shape = m_s.m_houses->pick( h );
            const MeshBuilder &light = m_o.m_models.propFar( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) );
            Vector3            lo{}, hi{};
            if ( light.triangleCount() && light.triangleCount() <= 260 && light.bounds( lo, hi ) )
            {
                Color keys[3] = { { 214, 190, 150, 255 }, { 140, 76, 58, 255 }, { 240, 236, 224, 255 } };
                const bool painted = !m_s.m_houses->m_walls.empty();
                if ( painted ) keys[0] = m_s.m_houses->m_walls[( h >> 8 ) % m_s.m_houses->m_walls.size()];
                if ( !m_s.m_houses->m_roofs.empty() )
                    keys[1] = m_s.m_houses->m_roofs[( h >> 16 ) % m_s.m_houses->m_roofs.size()];
                const Vector3 pos = at( tc, front + hi.x, 0.1f );
                const float   yaw = m_s.m_heading + ( m_s.m_side > 0.0f ? 0.0f : Tau * 0.5f );
                const float   bright = 0.92f + 0.16f * static_cast<float>( ( h >> 24 ) % 100 ) / 100.0f;
                const Color  *k = painted ? keys : nullptr;
                const size_t n0 = m_o.m_near.vertexCount();
                m_o.m_near.append( light, pos, yaw, 1.0f, bright, k, &m_s.m_season );
                if ( m_s.m_rule )
                    m_o.m_near.wear( n0, &light, pos.y,
                                     upkeepHouse( upkeepOf( *m_s.m_rule ), hash64( h + 101 ),
                                                  upkeepPeels( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ) ),
                                     true );
                plainHouse( m_o.m_far, front, tc - half + 0.02f, tc + half - 0.02f, h );
                return;
            }
        }
        plainHouse( m_o.m_near, front, tc - half + 0.02f, tc + half - 0.02f, h );
        plainHouse( m_o.m_far, front, tc - half + 0.02f, tc + half - 0.02f, h );
    }

    /** @brief A hump-backed bridge of brick over the canal. */
    void bridge() const
    {
        const int   parts = 8;
        const float span = m_l.m_canal, rise = 1.9f;
        auto        deck = [&]( int i )
        {
            const float u = static_cast<float>( i ) / parts;
            return std::pair{ m_w + span * u, 0.2f + rise * std::sin( Tau * 0.5f * u ) };
        };
        auto belly = [&]( int i )
        {
            const float u = static_cast<float>( i ) / parts;
            return std::max( m_s.m_water - 0.3f, m_s.m_water - 0.3f + ( rise - m_s.m_water ) * std::sin( Tau * 0.5f * u ) * 0.82f );
        };
        for ( int i = 0; i < parts; ++i )
        {
            const auto [a0, y0] = deck( i );
            const auto [a1, y1] = deck( i + 1 );
            strip( m_o.m_ground, a0, y0, a1, y1, m_s.m_paving, 0.15f, 0.85f );
            for ( float t : { 0.15f, 0.85f } )
            {
                m_o.m_ground.quad( at( t, a0, belly( i ) ), at( t, a0, y0 + 0.25f ), at( t, a1, y1 + 0.25f ),
                                   at( t, a1, belly( i + 1 ) ), m_l.m_wall );
                m_o.m_near.tube( at( t, a0, y0 + 1.0f ), at( t, a1, y1 + 1.0f ), 0.04f, 3, m_l.m_paint );
                m_o.m_near.tube( at( t, a0, y0 + 0.2f ), at( t, a0, y0 + 1.0f ), 0.03f, 3, m_l.m_paint );
            }
        }
    }

    /** @brief Tetrapods heaped against the wall (from afar a slope of grey). */
    void tetrapods() const
    {
        static const Vector3 arms[4] = { { 0.0f, 1.0f, 0.0f }, { 0.94f, -0.33f, 0.0f }, { -0.47f, -0.33f, 0.82f },
                                         { -0.47f, -0.33f, -0.82f } };
        for ( int i = 0; i < 4; ++i )
        {
            const uint64_t h = hash64( m_s.m_seed + static_cast<uint64_t>( m_s.m_j * 8 + i ) );
            const Vector3  c = at( 0.25f * static_cast<float>( i % 4 ) + 0.1f,
                                   m_w + 0.8f + ( i % 2 ) * 1.3f + static_cast<float>( h % 50 ) * 0.01f,
                                   m_s.m_water + ( i % 2 ? 0.25f : 0.9f ) );
            const float    turn = static_cast<float>( ( h >> 8 ) % 628 ) * 0.01f;
            for ( const Vector3 &a : arms )
            {
                const Vector3 tip = { c.x + ( a.x * std::cos( turn ) - a.z * std::sin( turn ) ) * 0.85f, c.y + a.y * 0.85f,
                                      c.z + ( a.x * std::sin( turn ) + a.z * std::cos( turn ) ) * 0.85f };
                m_o.m_near.tube( c, tip, 0.26f, 4, Color{ 166, 164, 156, 255 } );
            }
        }
        strip( m_o.m_far, m_w, m_s.m_water + 1.3f, m_w + 3.0f, m_s.m_water - 0.1f, Color{ 150, 148, 140, 255 } );
    }

    /** @brief Builds the segment. */
    void build()
    {
        wall();
        rail();
        // The railing stops the car like any wall at the roadside.
        for ( float t : { 0.25f, 0.75f } )
        {
            const double s = ( static_cast<double>( m_s.m_j ) + static_cast<double>( t ) ) * SegmentLength;
            m_o.m_colliders.push_back( { s, m_s.m_side * ( m_s.m_edge + m_w - 0.35f ), 0.5f, true } );
        }
        const bool free = !m_s.m_reserved && !m_s.m_lamp;
        const bool treeHere = m_l.m_tree >= 0 && every( m_l.m_kind == FrontE::CANAL ? 7 : 5, 1 ) && !m_s.m_lamp;
        if ( treeHere ) tree();
        switch ( m_l.m_kind )
        {
        case FrontE::PROMENADE:
            if ( free && every( 8, 3 ) ) bench( 0.5f );
            if ( free && every( 34, 14 ) ) kiosk();
            if ( m_l.m_beach ) beach();
            boats( 17 );
            break;
        case FrontE::CANAL:
            farQuay();
            if ( free && every( 4, 2 ) && roll( 81 ) < 0.7f ) bikes();
            boats( 4 );
            if ( m_s.m_j % 46 == 23 ) bridge();
            break;
        case FrontE::LAGOON:
            if ( every( 9, 4 ) ) stairs();
            if ( every( 3, 0 ) )
            {
                pole( 0.3f, m_w + 1.0f, Color{ 190, 48, 44, 255 } );
                pole( 0.42f, m_w + 1.5f, Color{ 40, 90, 170, 255 } );
            }
            if ( !m_l.m_boats.empty() && every( 14, 6 ) )
            {
                // Gondolas side by side, their bows to the quay.
                for ( int k = 0; k < 3; ++k )
                    afloat( m_l.m_boats[0], m_w + 6.4f, 0.1f + 0.42f * static_cast<float>( k ), yawToRoad() - m_s.m_heading,
                            0.0f, static_cast<uint64_t>( 50 + k * 7 ) );
            }
            if ( every( 26, 17 ) )
            {
                // A landing stage on posts.
                bar( m_o.m_near, 0.0f, 1.0f, m_w, m_w + 3.2f, -0.55f, -0.4f, Color{ 122, 90, 60, 255 }, true );
                bar( m_o.m_far, 0.0f, 1.0f, m_w, m_w + 3.2f, -0.55f, -0.4f, Color{ 122, 90, 60, 255 } );
                for ( float t : { 0.1f, 0.9f } )
                    m_o.m_near.cylinder( at( t, m_w + 3.0f, m_s.m_water - 0.5f ), 0.14f, 0.14f, -m_s.m_water + 1.0f, 6,
                                         Color{ 90, 70, 50, 255 } );
            }
            break;
        case FrontE::MALECON:
            if ( free && roll( 82 ) < 0.09f )
            {
                person( roll( 83 ), m_w - 0.3f, 0.22f, Tau * 0.25f, LifeDoingE::SITS, 84 );
                if ( roll( 85 ) < 0.6f )
                    person( roll( 83 ) * 0.6f + 0.35f, m_w - 0.3f, 0.22f, Tau * 0.25f, LifeDoingE::SITS, 86 );
            }
            if ( free && every( 19, 7 ) ) person( 0.5f, m_w - 0.9f, 0.15f, Tau * 0.25f, LifeDoingE::ANGLES, 87 );
            if ( m_l.m_tetrapods )
                tetrapods();
            else
            {
                // Waves breaking against the wall.
                const float b = roll( 88 );
                strip( m_o.m_ground, m_w + 0.03f, m_s.m_water + 0.05f, m_w + 1.0f + 2.2f * b, m_s.m_water + 0.05f,
                       Color{ 244, 248, 250, 255 } );
                if ( b > 0.62f )
                    for ( int k = 0; k < 5; ++k )
                        m_o.m_near.blob( at( 0.1f + 0.2f * static_cast<float>( k ), m_w + 0.35f,
                                             m_s.m_water + 0.4f + 1.4f * ( b - 0.6f ) * ( k % 3 ) ),
                                         Vector3{ 0.45f, 0.5f + 0.2f * ( k % 2 ), 0.6f }, Color{ 238, 246, 250, 255 },
                                         static_cast<unsigned>( m_s.m_j + k ), 0.6f );
            }
            boats( 23 );
            break;
        case FrontE::RIVERSIDE:
            if ( every( 16, 9 ) ) stairs();
            if ( free && every( 10, 4 ) ) bench( 0.5f );
            boats( 9 );
            break;
        default:
            if ( every( 2, 0 ) ) quayIron();
            if ( free && every( 7, 3 ) ) cargo();
            if ( free && every( 13, 8 ) && roll( 89 ) < 0.75f )
                person( 0.5f, m_w - 0.6f, 0.15f, Tau * 0.25f, LifeDoingE::ANGLES, 90 );
            boats( 5 );
            break;
        }
    }
};

}   // namespace

const FrontLook &frontLook( const BiomeDef &place )
{
    static const FrontLook plain;
    const Fronts          &f = fronts();
    const auto             it = f.m_places.find( &place );
    return it == f.m_places.end() ? plain : it->second.first;
}

int frontParticular( const BiomeDef &place )
{
    const Fronts &f = fronts();
    const auto    it = f.m_places.find( &place );
    return it == f.m_places.end() ? 0 : it->second.second;
}

int frontErrors()
{
    return fronts().m_errors;
}

void frontLand( const FrontLook &look, float edge, float level, float side, float *lateral, float *height, int rows )
{
    const float bed = level - 3.0f, wall = edge + look.m_width;
    const float away[3] = { wall, wall + 0.05f, wall + look.m_canal };
    float       last = edge;
    height[0] = std::min( height[0], 0.0f );
    for ( int k = 1; k < rows; ++k )
    {
        float a = std::max( std::abs( lateral[k] ), last + 0.05f ), h = bed;
        if ( k <= 2 || ( k == 3 && look.m_canal > 0.0f ) )
        {
            a = away[k - 1];
            if ( k == 1 ) h = 0.0f;
        }
        else if ( look.m_canal > 0.0f )
        {
            if ( k == 4 ) a = away[2] + 0.05f;
            h = 0.0f;
        }
        last = a;
        lateral[k] = side * a;
        height[k] = h;
    }
}

void buildWaterfront( const FrontSite &site, FrontOut out )
{
    if ( !site.m_look || !site.m_at ) return;
    Builder b{ site, out, *site.m_look, site.m_look->m_width };
    b.build();
}

}   // namespace sunstreak
