/**
 * @file SideStreet.cpp
 * @brief Builds the side streets of the towns (see SideStreet.h).
 * @author Rene Weller
 */
#include "SideStreet.h"

#include "Everyday.h"
#include "MathUtil.h"
#include "Pavement.h"
#include "People.h"
#include "Rng.h"
#include "StreetBake.h"
#include "Streetscape.h"
#include "PlateDraw.h"
#include "Upkeep.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace sunstreak
{
namespace
{

/** @brief How a side street ends. */
enum class EndE
{
    CROSS,   ///< a T: a cross street with a house across it
    BEND,    ///< it turns away, a house across the sight
    OPEN     ///< it runs on into the haze
};

/** @brief A house chosen for a plot along the side street. */
struct House
{
    PropKindE   m_kind = PropKindE::HOUSE;   ///< which prop
    uint64_t    m_variant = 0;               ///< which of its variants
    Color       m_keys[3] = {};              ///< its paint
    bool        m_painted = false;           ///< m_keys holds
    bool        m_backwards = false;         ///< its front is -z (else +x)
    float       m_scale = 1.0f;              ///< its size
    float       m_halfDeep = 4.0f;           ///< half its depth, front to back
    float       m_halfWide = 4.0f;           ///< half its width, along the street
    Vector3     m_mid{};                     ///< the middle of its walls in the model
};

/** @brief The work of building one side street. */
class Builder
{
public:
    /**
     * @brief Starts a side street.
     * @param[in]     site    where
     * @param[in]     models  the props
     * @param[in,out] out     the meshes it goes into
     */
    Builder( const SideSite &site, const Models &models, SideMeshes out )
        : m_site( site ), m_models( models ), m_out( out ), m_road0( out.m_road.triangleCount() ),
          m_near0( out.m_near.triangleCount() ), m_far0( out.m_far.triangleCount() ),
          m_left( countryInfo( site.m_rule->m_country ).m_left ),
          m_fleet( countryInfo( site.m_rule->m_country ).m_fleet )
    {
        const float roll = hashFloat( site.m_seed, 1 );
        m_end = roll < 0.55f ? EndE::CROSS : roll < 0.8f ? EndE::BEND : EndE::OPEN;
        m_bend = hashFloat( site.m_seed, 2 ) < 0.5f ? -10.0f : 10.0f;
        m_half = SideRoadHalf + clampf( site.m_pave, 2.0f, 3.0f );
    }

    /** @brief Builds it all, the most important first (what no longer fits the budget stays away). */
    void build()
    {
        surface();
        closing();
        flanks();
        waiting();
        lamp();
        walkers();
        trees();
        parked();
        wires();
    }

private:
    const SideSite &m_site;     ///< where
    const Models   &m_models;   ///< the props
    SideMeshes      m_out;      ///< the meshes
    const size_t    m_road0;    ///< the road mesh's triangles before
    const size_t    m_near0;    ///< the near mesh's
    const size_t    m_far0;     ///< the far mesh's
    const bool      m_left;     ///< traffic keeps left
    const FleetE    m_fleet;    ///< the part of the world
    EndE            m_end = EndE::OPEN;   ///< how it ends
    float           m_bend = 0.0f;        ///< how far a bend carries it aside (m)
    float           m_half = 6.0f;        ///< from the middle line to the house fronts (m)

    /** @return the triangles still free close by */
    size_t nearFree() const
    {
        const size_t used = m_out.m_road.triangleCount() - m_road0 + m_out.m_near.triangleCount() - m_near0;
        return used < SideNearBudget ? SideNearBudget - used : 0;
    }

    /** @return the triangles still free from afar */
    size_t farFree() const
    {
        const size_t used = m_out.m_road.triangleCount() - m_road0 + m_out.m_far.triangleCount() - m_far0;
        return used < SideFarBudget ? SideFarBudget - used : 0;
    }

    /**
     * @brief How far the middle line has turned aside.
     * @param[in] d  metres from the road
     * @return metres along the road
     */
    float turn( float d ) const
    {
        return m_end == EndE::BEND ? m_bend * smoothstepf( 52.0f, 84.0f, d ) : 0.0f;
    }

    /**
     * @brief A point of the side street.
     * @param[in] d     metres from the road
     * @param[in] w     metres from the middle line
     * @param[in] lift  above the ground
     * @return the point
     */
    Vector3 at( float d, float w, float lift ) const { return m_site.m_ground( d, w + turn( d ), lift ); }

    /**
     * @brief The yaw with which a model's front shows a way.
     * @param[in] front      the way (horizontal)
     * @param[in] backwards  the model's front is -z, not +x
     * @return the yaw
     */
    static float yawFor( Vector3 front, bool backwards )
    {
        return backwards ? std::atan2( front.x, -front.z ) : std::atan2( front.z, front.x );
    }

    /** @brief The roadway, its two pavements with their kerbs, the markings. */
    void surface()
    {
        const PavementLook &look = pavementLook( *m_site.m_rule );
        const Color         asphalt = m_site.m_roadColour;
        const Color         stone = look.m_kerb[0].a ? look.m_kerb[0] : Color{ 164, 162, 156, 255 };
        const Color         paint = { 214, 214, 206, 255 };
        const float         end = m_end == EndE::CROSS ? 72.0f : SideDepth;
        const float         from = m_site.m_pave;
        // How much of the lamp's light (at 24 m) falls on a point.
        auto lit = []( float d, float w ) { return clampf( 1.0f - std::hypot( d - 24.0f, w - 3.5f ) / 11.0f, 0.0f, 1.0f ); };
        auto road = [&]( float d0, float d1, float w0, float w1 )
        {
            m_out.m_road.quad( at( d0, w0, 0.07f ), at( d1, w0, 0.07f ), at( d1, w1, 0.07f ), at( d0, w1, 0.07f ),
                               asphalt, Mat{ 0.0f, 0.16f } );
        };
        for ( float d = 0.0f; d < end - 0.1f; d += 6.0f ) road( d, std::min( end, d + 6.0f ), -SideRoadHalf, SideRoadHalf );
        for ( float d = from; d < end - 0.1f; d += 6.0f )
        {
            const float e = std::min( end, d + 6.0f );
            for ( float s : { -1.0f, 1.0f } )
            {
                const float   kerb = s * SideRoadHalf, back = s * m_half;
                const Vector3 p[4] = { at( d, kerb, 0.19f ), at( d, back, 0.19f ), at( e, back, 0.19f ),
                                       at( e, kerb, 0.19f ) };
                const float   width = m_half - SideRoadHalf;
                const Vector2 st[4] = { { d, 0.0f }, { d, width }, { e, width }, { e, 0.0f } };
                const float   lamp[4] = { lit( d, kerb ), lit( d, back ), lit( e, back ), lit( e, kerb ) };
                paveQuad( m_out.m_road, p, st, lamp, look );
                m_out.m_road.quad( at( d, kerb, 0.04f ), at( e, kerb, 0.04f ), at( e, kerb, 0.19f ), at( d, kerb, 0.19f ),
                                   stone );
            }
        }
        // The dashes down the middle and the stop line of the lane that waits.
        for ( float d = from + 6.0f; d < end - 3.0f; d += 7.0f )
            m_out.m_road.quad( at( d, -0.07f, 0.085f ), at( d + 3.0f, -0.07f, 0.085f ), at( d + 3.0f, 0.07f, 0.085f ),
                               at( d, 0.07f, 0.085f ), paint, Mat{ 0.0f, 0.3f } );
        const float lane = laneSide();
        m_out.m_road.quad( at( from + 0.4f, 0.1f * lane, 0.085f ), at( from + 0.8f, 0.1f * lane, 0.085f ),
                           at( from + 0.8f, ( SideRoadHalf - 0.2f ) * lane, 0.085f ),
                           at( from + 0.4f, ( SideRoadHalf - 0.2f ) * lane, 0.085f ), paint, Mat{ 0.0f, 0.3f } );
        if ( m_end == EndE::CROSS )
        {
            // The cross street at its end: roadway and the far pavement.
            road( 72.0f, 78.0f, -16.0f, 16.0f );
            const Vector3 p[4] = { at( 78.0f, -16.0f, 0.19f ), at( 80.0f, -16.0f, 0.19f ), at( 80.0f, 16.0f, 0.19f ),
                                   at( 78.0f, 16.0f, 0.19f ) };
            const Vector2 st[4] = { { 0.0f, 0.0f }, { 0.0f, 2.0f }, { 32.0f, 2.0f }, { 32.0f, 0.0f } };
            const float   dark[4] = {};
            paveQuad( m_out.m_road, p, st, dark, look );
        }
    }

    /** @return the side (-1 or 1 in w) of the lane that drives towards the road */
    float laneSide() const
    {
        const float right = Vector3DotProduct( headingRight( std::atan2( m_site.m_out.x, -m_site.m_out.z ) ), m_site.m_along );
        return ( right > 0.0f ) != m_left ? 1.0f : -1.0f;
    }

    /**
     * @brief Chooses a house of the place.
     * @param[in]  hash  its number
     * @param[out] out   the house
     * @return false if the place has none that fits
     */
    bool choose( uint64_t hash, House &out ) const
    {
        if ( m_site.m_houses.empty() ) return false;
        for ( int attempt = 0; attempt < 4; ++attempt )
        {
            const uint64_t h = hash64( hash + static_cast<uint64_t>( attempt ) * 7919 );
            const float    roll = static_cast<float>( h % 9973 ) / 9973.0f * m_site.m_houses.back().second;
            size_t         k = 0;
            while ( k + 1 < m_site.m_houses.size() && roll >= m_site.m_houses[k].second ) ++k;
            const size_t         r = m_site.m_houses[k].first;
            const PropRule      &pr = m_site.m_rule->m_props[r];
            const BuildingStyle *style = m_site.m_styles && m_site.m_styles->m_any ? m_site.m_styles->m_ofRule[r] : nullptr;
            out.m_kind = style ? PropKindE::LANDMARK : pr.m_kind;
            out.m_variant = style ? static_cast<uint64_t>( style->pick( hash64( h + 1 ) ) )
                            : pr.m_variant >= 0 ? static_cast<uint64_t>( pr.m_variant )
                                                : hash64( h + 1 );
            out.m_scale = style ? 1.0f : lerpf( pr.m_scaleMin, pr.m_scaleMax, hashFloat( h, 3 ) );
            out.m_backwards = !style && ( pr.m_kind == PropKindE::HOUSE || pr.m_kind == PropKindE::HUT ||
                                          pr.m_kind == PropKindE::CABIN || pr.m_kind == PropKindE::BARN ||
                                          pr.m_kind == PropKindE::SNOW_HOUSE || pr.m_kind == PropKindE::NEON_TOWER );
            const Color *defaults = m_models.keys( out.m_kind );
            out.m_painted = defaults != nullptr;
            if ( defaults )
            {
                out.m_keys[0] = pr.m_a.a ? pr.m_a : defaults[0];
                out.m_keys[1] = pr.m_b.a ? pr.m_b : defaults[1];
                out.m_keys[2] = pr.m_c.a ? pr.m_c : defaults[2];
                if ( style && !style->m_walls.empty() ) out.m_keys[0] = style->m_walls[hash64( h + 8 ) % style->m_walls.size()];
                if ( style && !style->m_roofs.empty() ) out.m_keys[1] = style->m_roofs[hash64( h + 9 ) % style->m_roofs.size()];
            }
            const MeshBuilder &full = m_models.prop( out.m_kind, out.m_variant );
            Vector3            lo{}, hi{};
            if ( !full.baseBox( 0.3f, lo, hi ) || hi.x - lo.x < 1.0f || hi.z - lo.z < 1.0f ) continue;
            out.m_mid = Vector3Scale( Vector3{ ( lo.x + hi.x ) * 0.5f, 0.0f, ( lo.z + hi.z ) * 0.5f }, out.m_scale );
            const float hx = ( hi.x - lo.x ) * 0.5f * out.m_scale, hz = ( hi.z - lo.z ) * 0.5f * out.m_scale;
            out.m_halfDeep = out.m_backwards ? hz : hx;
            out.m_halfWide = out.m_backwards ? hx : hz;
            if ( out.m_halfDeep <= 9.0f && out.m_halfWide <= 11.0f ) return true;
        }
        return false;
    }

    /**
     * @brief Puts up a house: in full while the budget lasts, else its far model (from afar a plain block where even
     *        that is too much).
     * @param[in] house   it
     * @param[in] d       the middle of its walls, metres from the road
     * @param[in] w       and from the middle line
     * @param[in] front   the way its front shows
     * @param[in] detail  draw it in full if it fits
     */
    void put( const House &house, float d, float w, Vector3 front, bool detail )
    {
        const float   yaw = yawFor( front, house.m_backwards );
        const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
        // Level with the lowest of the ground under it.
        float low = 1e9f;
        for ( float dd : { -1.0f, 1.0f } )
            for ( float dw : { -1.0f, 1.0f } )
                low = std::min( low, at( d + dd * house.m_halfDeep, w + dw * house.m_halfWide, 0.0f ).y );
        Vector3 pos = at( d, w, 0.0f );
        pos = Vector3Subtract( pos, Vector3Add( Vector3Scale( L, house.m_mid.x ), Vector3Scale( F, house.m_mid.z ) ) );
        pos.y = low;
        const MeshBuilder &full = m_models.prop( house.m_kind, house.m_variant );
        const MeshBuilder &light = m_models.propFar( house.m_kind, house.m_variant );
        const Color       *keys = house.m_painted ? house.m_keys : nullptr;
        const float        bright = 0.9f + 0.2f * hashFloat( m_site.m_seed + static_cast<uint64_t>( d * 7.0f ), w > 0.0f );
        const MeshBuilder *nearOne = detail && full.triangleCount() + 4000 <= nearFree() ? &full : &light;
        if ( nearOne->triangleCount() && nearOne->triangleCount() <= nearFree() )
        {
            const size_t n0 = m_out.m_near.vertexCount();
            m_out.m_near.append( *nearOne, pos, yaw, house.m_scale, bright, keys, &m_site.m_season );
            m_out.m_near.wear( n0, nearOne, pos.y, wornHouse( house, pos ), true );
            m_out.m_near.shadeBelow( n0, pos.y + 0.05f, 0.8f );
        }
        else
            block( m_out.m_near, house, d, w, low, nearFree() );
        if ( light.triangleCount() && light.triangleCount() + 400 <= farFree() )
        {
            const size_t f0 = m_out.m_far.vertexCount();
            m_out.m_far.append( light, pos, yaw, house.m_scale, bright, keys, &m_site.m_season );
            m_out.m_far.wear( f0, &light, pos.y, wornHouse( house, pos ), false );
        }
        else
            block( m_out.m_far, house, d, w, low, farFree() );
    }

    /**
     * @brief What a house of the side street carries (data/upkeep.txt).
     * @param[in] house  it
     * @param[in] pos    where it stands
     * @return its wear
     */
    HouseWear wornHouse( const House &house, Vector3 pos ) const
    {
        const uint64_t at = m_site.m_seed + static_cast<uint64_t>( std::abs( pos.x * 13.0f + pos.z * 7.0f ) );
        return m_site.m_rule ? upkeepHouse( upkeepOf( *m_site.m_rule ), hash64( at ), upkeepPeels( house.m_kind, house.m_variant ) )
                             : HouseWear{};
    }

    /**
     * @brief A plain block with a flat roof in a house's colours.
     * @param[in,out] m      the mesh
     * @param[in]     house  the house
     * @param[in]     d      its middle, metres from the road
     * @param[in]     w      and from the middle line
     * @param[in]     foot   the height it stands on
     * @param[in]     free   triangles left
     */
    void block( MeshBuilder &m, const House &house, float d, float w, float foot, size_t free ) const
    {
        if ( free < 10 ) return;
        const Color wall = house.m_painted ? house.m_keys[0] : Color{ 176, 168, 156, 255 };
        const Color roof = house.m_painted ? house.m_keys[1] : Color{ 110, 90, 80, 255 };
        const float tall = std::min( 12.0f, m_models.prop( house.m_kind, house.m_variant ).extent().y * house.m_scale );
        Vector3     c[4];
        int         k = 0;
        for ( const auto &[dd, dw] : { std::pair{ -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } } )
        {
            c[k] = at( d + dd * house.m_halfDeep, w + dw * house.m_halfWide, 0.0f );
            c[k++].y = foot;
        }
        const Vector3 up = { 0.0f, tall, 0.0f };
        for ( int i = 0; i < 4; ++i )
            m.quad( c[i], c[( i + 1 ) % 4], Vector3Add( c[( i + 1 ) % 4], up ), Vector3Add( c[i], up ), wall );
        m.quad( Vector3Add( c[0], up ), Vector3Add( c[1], up ), Vector3Add( c[2], up ), Vector3Add( c[3], up ), roof );
    }

    /** @brief The houses along both sides, the nearest in full: a few wide ones each, or up to nine narrow ones. */
    void flanks()
    {
        // They begin behind the road's own first row of houses.
        const float limit = m_end == EndE::CROSS ? 71.0f : m_end == EndE::BEND ? 72.0f : SideDepth;
        float       next[2] = { m_site.m_pave + 13.0f, m_site.m_pave + 13.0f };
        for ( int i = 0; i < 9; ++i )
            for ( int s = 0; s < 2; ++s )
            {
                const float side = s == 0 ? -1.0f : 1.0f;
                House       house;
                if ( !choose( hash64( m_site.m_seed + 100 + static_cast<uint64_t>( i * 2 + s ) ), house ) ) continue;
                const float d = next[s] + house.m_halfWide;
                if ( d + house.m_halfWide > limit ) continue;
                const bool closed = m_site.m_styles && m_site.m_styles->m_any;
                next[s] = d + house.m_halfWide +
                          ( closed ? 0.3f : 2.0f + 4.0f * hashFloat( m_site.m_seed + 101, static_cast<uint64_t>( i * 2 + s ) ) );
                put( house, d, side * ( m_half + 0.15f + house.m_halfDeep ), Vector3Scale( m_site.m_along, -side ), i == 0 );
            }
    }

    /** @brief The house that closes the sight. */
    void closing()
    {
        if ( m_end == EndE::OPEN ) return;
        for ( int i = 0; i < 2; ++i )
        {
            House house;
            if ( !choose( hash64( m_site.m_seed + 200 + static_cast<uint64_t>( i ) ), house ) ) continue;
            const float front = m_end == EndE::CROSS ? 80.2f : 85.0f;
            // (The second stands beside the first: a T shows more than one roof.)
            const float w = i == 0 ? 0.0f : ( m_bend > 0.0f ? -1.0f : 1.0f ) * ( 2.0f * house.m_halfWide + 2.0f );
            put( house, front + house.m_halfDeep, w, Vector3Negate( m_site.m_out ), false );
        }
    }

    /**
     * @brief The number plate of a standing vehicle, on the end seen from the main road.
     * @param[in] hash  which vehicle
     * @param[in] way   the way it faces
     * @param[in] ends  where its plates sit
     * @param[in] spot  where it stands
     * @param[in] yaw   the way it faces, as an angle
     */
    void plate( uint64_t hash, Vector3 way, Vector2 ends, Vector3 spot, float yaw )
    {
        if ( nearFree() < PlateFarTriangles ) return;
        PlateContext home;
        home.m_country = m_site.m_rule->m_country;
        home.m_region = m_site.m_rule->m_region;
        home.m_is = m_site.m_rule->m_is;
        home.m_fleet = m_fleet;
        // Seen is the end towards the main road: the rear of what drives away from it.
        const bool rear = way.x * m_site.m_out.x + way.z * m_site.m_out.z > 0.0f;
        addParkedPlate( m_out.m_near, home, hash64( hash + 5 ), rear, ends, spot, yaw );
    }

    /**
     * @brief Films a standing vehicle in the place's road dirt, as dirty as the cars that drive there.
     * @param[in,out] m       the mesh it was appended to
     * @param[in]     first   its first vertex
     * @param[in]     foot    the height of its wheels' foot
     * @param[in]     hash    which
     * @param[in]     length  its length (a two-wheeler stays as it is)
     */
    void soil( MeshBuilder &m, size_t first, float foot, uint64_t hash, float length ) const
    {
        if ( length <= 2.4f ) return;
        const CarDirt dirt = upkeepCars( upkeepOf( *m_site.m_rule ), m_site.m_season.m_winter );
        m.grime( first, foot, dirt.m_color, upkeepCarGrime( dirt, hash64( hash + 9 ), 0.9f, 0.0f ) );
    }

    /**
     * @brief Puts a standing vehicle of the region, if it fits the budget.
     * @param[in] hash   which
     * @param[in] d      metres from the road of its end nearer the road
     * @param[in] w      from the middle line
     * @param[in] way    the way it faces
     * @return its length (0: none)
     */
    float vehicle( uint64_t hash, float d, float w, Vector3 way )
    {
        const EverydayData &traffic = everydayData();
        const EverydayMix  *mix = m_site.m_rule->m_country && !m_models.m_parkedSizes.empty()
                                      ? everydayMix( traffic, m_site.m_rule->m_is )
                                      : nullptr;
        const uint32_t      bit = 1u << static_cast<int>( m_fleet );
        std::vector<size_t> locals;
        for ( size_t i = 0; i < m_models.m_parked.size(); ++i )
            if ( m_models.m_parked[i].m_fleets & bit ) locals.push_back( i );
        const bool  regional = !locals.empty() && ( !mix || static_cast<float>( hash % 100 ) < mix->m_local );
        const float yaw = std::atan2( -way.x, way.z );
        if ( !regional && mix )
        {
            const auto [body, colour] = parkedCar( *mix, hash64( hash + 1 ) );
            const size_t       b = static_cast<size_t>( body );
            const MeshBuilder &full = m_models.m_parkedBodies[b * 2];
            const MeshBuilder &light = m_models.m_parkedBodies[b * 2 + 1];
            const float        length = m_models.m_parkedSizes[b].y;
            const EverydayPaint &paint = traffic.m_paints[static_cast<size_t>( colour )];
            const Color          keys[3] = { paint.m_body, paint.m_roof, paint.m_body };
            const Vector3        spot = at( d + length * 0.5f, w, 0.07f );
            if ( full.triangleCount() > nearFree() ) return 0.0f;
            const size_t n0 = m_out.m_near.vertexCount();
            m_out.m_near.append( full, spot, yaw, 1.0f, 1.0f, keys );
            soil( m_out.m_near, n0, spot.y, hash, length );
            plate( hash, way, m_models.m_parkedEnds[b], spot, yaw );
            if ( light.triangleCount() <= farFree() )
            {
                const size_t f0 = m_out.m_far.vertexCount();
                m_out.m_far.append( light, spot, yaw, 1.0f, 1.0f, keys );
                soil( m_out.m_far, f0, spot.y, hash, length );
            }
            return length;
        }
        if ( locals.empty() ) return 0.0f;
        const ParkedModel &car = m_models.m_parked[locals[( hash >> 8 ) % locals.size()]];
        const Vector3      spot = at( d + car.m_length * 0.5f, w, 0.07f );
        if ( car.m_full->triangleCount() > nearFree() ) return 0.0f;
        const std::array<Color, 3> paint = car.keys();
        const Color               *keys = car.m_keyed ? paint.data() : nullptr;
        const size_t n0 = m_out.m_near.vertexCount();
        m_out.m_near.append( *car.m_full, spot, yaw, 1.0f, 1.0f, keys );
        soil( m_out.m_near, n0, spot.y, hash, car.m_length );
        plate( hash, way, car.m_ends, spot, yaw );
        if ( car.m_far->triangleCount() <= farFree() )
        {
            const size_t f0 = m_out.m_far.vertexCount();
            m_out.m_far.append( *car.m_far, spot, yaw, 1.0f, 1.0f, keys );
            soil( m_out.m_far, f0, spot.y, hash, car.m_length );
        }
        return car.m_length;
    }

    /** @brief One or two vehicles wait at the stop line. */
    void waiting()
    {
        const float w = laneSide() * 1.5f;
        float       d = m_site.m_pave + 1.0f;
        const int   n = 1 + static_cast<int>( hashFloat( m_site.m_seed, 5 ) * 2.0f );
        for ( int i = 0; i < n; ++i )
        {
            const float length = vehicle( hash64( m_site.m_seed + 300 + static_cast<uint64_t>( i ) ), d, w,
                                          Vector3Negate( m_site.m_out ) );
            if ( length <= 0.0f ) break;
            m_out.m_colliders.push_back(
                { m_site.m_s + static_cast<double>( w ), m_site.m_side * ( m_site.m_edge + d + length * 0.5f ), 1.0f } );
            d += length + 1.6f;
        }
    }

    /** @brief A car or two at the kerb further in. */
    void parked()
    {
        for ( int i = 0; i < 2; ++i )
        {
            if ( hashFloat( m_site.m_seed + 6, static_cast<uint64_t>( i ) ) > 0.75f ) continue;
            const float w = ( i == 0 ? -2.1f : 2.1f );
            const float d = 28.0f + 14.0f * static_cast<float>( i ) + 6.0f * hashFloat( m_site.m_seed + 7, static_cast<uint64_t>( i ) );
            vehicle( hash64( m_site.m_seed + 310 + static_cast<uint64_t>( i ) ), d, w,
                     Vector3Scale( m_site.m_out, w * laneSide() > 0.0f ? -1.0f : 1.0f ) );
        }
    }

    /** @brief A street lamp. */
    void lamp()
    {
        const StreetStyle &style = streetStyle( *m_site.m_rule );
        const Vector3      foot = at( 24.0f, SideRoadHalf + 0.5f, 0.19f );
        if ( style.m_lamp >= 0 )
        {
            const MeshBuilder &post = m_models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( style.m_lamp ) );
            if ( post.triangleCount() <= nearFree() )
                m_out.m_near.append( post, foot, yawFor( Vector3Negate( m_site.m_along ), false ), 1.0f );
            return;
        }
        if ( nearFree() < 40 ) return;
        m_out.m_near.cylinder( foot, 0.09f, 0.07f, 4.4f, 6, Color{ 62, 66, 70, 255 } );
        m_out.m_near.box( Vector3{ foot.x, foot.y + 4.55f, foot.z }, Vector3{ 0.2f, 0.16f, 0.2f },
                          Color{ 255, 226, 170, 255 }, Mat{ 0.9f, 0.3f } );
    }

    /** @brief Two or three people on its pavements, standing. */
    void walkers()
    {
        LookContext ctx;
        ctx.m_fleet = m_fleet;
        ctx.m_country = m_site.m_rule->m_country;
        ctx.m_region = m_site.m_rule->m_region;
        ctx.m_place = m_site.m_rule->m_is.m_key;
        ctx.m_winter = m_site.m_season.m_winter > 0.4f;
        const int n = 2 + static_cast<int>( hashFloat( m_site.m_seed, 8 ) * 2.0f );
        for ( int i = 0; i < n; ++i )
        {
            const uint64_t h = hash64( m_site.m_seed + 400 + static_cast<uint64_t>( i ) );
            MeshBuilder    figure;
            buildFigure( pickLook( ctx, h ), figure, FigureDetailE::BAKED );
            if ( figure.triangleCount() > nearFree() ) return;
            const float side = i % 2 ? 1.0f : -1.0f;
            const float d = m_site.m_pave + 2.0f + 11.0f * static_cast<float>( i ) + 5.0f * hashFloat( h, 1 );
            const float yaw = std::atan2( -m_site.m_out.x, m_site.m_out.z ) + ( ( h >> 20 ) & 1 ? Tau * 0.5f : 0.0f );
            m_out.m_near.append( figure, at( d, side * ( SideRoadHalf + 0.9f + 0.8f * hashFloat( h, 2 ) ), 0.19f ), yaw, 1.0f );
        }
    }

    /** @brief A tree or two, where the town has street trees. */
    void trees()
    {
        const StreetStyle &style = streetStyle( *m_site.m_rule );
        if ( style.m_trees.empty() ) return;
        for ( int i = 0; i < 2; ++i )
        {
            const uint64_t h = hash64( m_site.m_seed + 500 + static_cast<uint64_t>( i ) );
            const TreeE    species = style.tree( h >> 32 );
            const Vector3  foot = at( 19.0f + 17.0f * static_cast<float>( i ), ( i ? 1.0f : -1.0f ) * ( SideRoadHalf + 0.7f ), 0.15f );
            const float    yaw = static_cast<float>( h % 628 ) * 0.01f;
            const bool     palm = species == TreeE::PALM;
            const int      variant = static_cast<int>( ( h >> 20 ) % 3 );
            const MeshBuilder &full = palm ? m_models.prop( PropKindE::PALM, h >> 40 ) : streetTree( species, variant, false );
            const MeshBuilder &light = palm ? m_models.propFar( PropKindE::PALM, h >> 40 ) : streetTree( species, variant, true );
            Color      keys[3] = { { 92, 128, 62, 255 }, { 244, 150, 30, 255 }, { 255, 255, 255, 255 } };
            SeasonLook look = m_site.m_season;
            if ( palm )
                look.m_autumn = look.m_bare = look.m_spring = 0.0f;
            else
                keys[0] = streetLeaf( species, look, h >> 16, m_site.m_month, *m_site.m_rule );
            const Color *paint = palm ? m_models.keys( PropKindE::PALM ) : keys;
            if ( full.triangleCount() > nearFree() ) return;
            m_out.m_near.append( full, foot, yaw, 0.85f, 1.0f, paint, &look );
            if ( light.triangleCount() <= farFree() ) m_out.m_far.append( light, foot, yaw, 0.85f, 1.0f, paint, &look );
        }
    }

    /** @brief Wires from house to house, where the town has them. */
    void wires()
    {
        const uint8_t has = streetStyle( *m_site.m_rule ).m_wires;
        if ( !( has & ( WiresTangle | WiresTidy | WiresLoose ) ) ) return;
        const int n = has & WiresTangle ? 9 : 4;
        for ( int i = 0; i < n; ++i )
        {
            if ( nearFree() < 16 ) return;
            const float d = 15.0f + 50.0f * hashFloat( m_site.m_seed + 9, static_cast<uint64_t>( i ) );
            const float skew = 8.0f * ( hashFloat( m_site.m_seed + 10, static_cast<uint64_t>( i ) ) - 0.5f );
            const float high = 5.0f + 1.6f * hashFloat( m_site.m_seed + 11, static_cast<uint64_t>( i ) );
            const Vector3 a = at( d, -m_half, high ), b = at( d + skew, m_half, high + 0.3f );
            Vector3       mid = Vector3Lerp( a, b, 0.5f );
            mid.y -= 0.45f;
            const Color black = { 26, 26, 28, 255 };
            m_out.m_near.tube( a, mid, 0.02f, 3, black );
            m_out.m_near.tube( mid, b, 0.02f, 3, black );
        }
    }
};

}   // namespace

void buildSideStreet( const SideSite &site, const Models &models, SideMeshes out )
{
    if ( !site.m_rule || !site.m_ground ) return;
    Builder( site, models, out ).build();
}

}   // namespace sunstreak
