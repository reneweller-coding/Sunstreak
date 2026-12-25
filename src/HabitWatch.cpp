/**
 * @file HabitWatch.cpp
 * @brief The opening bridge and the points for a village's bumps.
 * @author Rene Weller
 */
#include "HabitWatch.h"

#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float LeafLength = static_cast<float>( BridgeSpan ) + 0.8f;   ///< the deck over the canal
constexpr float DeckTop = 0.09f;                                        ///< the deck's height over the road

/** @brief The parts of a bridge. */
enum PartE
{
    LEAF,     ///< the moving deck (its hinge at the origin, reaching along +z)
    FRAME,    ///< what stands still
    BEAMS,    ///< a balance bridge's beams overhead (the pivot at the origin)
    LAMPS,    ///< the lamps lit on the left
    LAMPS2    ///< and those on the right
};

}   // namespace

void HabitWatch::reset()
{
    m_has = false;
    m_open = m_openFor = m_bellIn = 0.0f;
    m_warning = m_pending = false;
    m_entry = -1;
}

bool HabitWatch::jumped( const PlayerCar &car )
{
    const HabitFeel &feel = car.m_habit;
    if ( car.m_crashTimer > 0.0f || car.m_offroad > 0.5f )
    {
        m_entry = -1;
        m_pending = false;
        return false;
    }
    if ( feel.m_event != 0 )
    {
        const bool flown = feel.m_event == 2;
        if ( feel.m_exit )
        {
            m_pending = flown && m_entry >= 0 && feel.m_segment - m_entry < 140;
            m_entry = -1;
        }
        else
            m_entry = flown ? feel.m_segment : -1;
        return false;
    }
    if ( m_pending && !car.m_airborne && feel.m_hop <= 0.0f )
    {
        m_pending = false;
        return true;
    }
    return false;
}

HabitWatch::Events HabitWatch::update( const Track &track, const PlayerCar &car, Traffic &traffic, float dt )
{
    Events events;
    // The bridge of the car's stage, or the one just left behind.
    Drawbridge bridge;
    const int  stage = track.stageAt( car.m_s );
    bool       found = stageDrawbridge( track, stage, bridge ) && car.m_s - bridge.m_s < 600.0;
    if ( !found ) found = stage > 0 && stageDrawbridge( track, stage - 1, bridge ) && car.m_s - bridge.m_s < 600.0;
    if ( found && bridge.m_s - car.m_s > 900.0 ) found = false;
    traffic.m_openBridge = -1.0;
    traffic.m_bridgeBoth = false;
    m_warning = false;
    if ( !found )
    {
        m_has = false;
        m_open = m_openFor = 0.0f;
        return events;
    }
    const bool fresh = !m_has || bridge.m_s != m_bridge.m_s;
    m_has = true;
    m_bridge = bridge;
    const double before = bridge.m_s - car.m_s;
    bool         onDeck = false;
    for ( const TrafficCar &c : traffic.m_cars )
        onDeck = onDeck || std::abs( c.m_s - bridge.m_s ) < 0.5 * BridgeSpan + 3.0;
    const float was = m_open;
    if ( bridge.m_opensBehind )
    {
        // Down till the car is past; then, with nothing on the deck, it opens for the boat.
        const bool raise = -before > 30.0;
        m_warning = raise;
        if ( fresh ) m_open = -before > 200.0 ? 1.0f : 0.0f;
        if ( !raise )
            m_open = approach( m_open, 0.0f, 0.5f, dt );
        else if ( m_open > 0.0f || ( !onDeck && -before > 55.0 ) )
            m_open = approach( m_open, 1.0f, 0.3f, dt );
        m_openFor = m_open > 0.0f ? m_openFor + dt : 0.0f;
        traffic.m_bridgeBoth = true;
    }
    else
    {
        // It comes down as the car nears, and for whatever else drives towards it.
        float target = bridgeOpenAhead( before );
        for ( const TrafficCar &c : traffic.m_cars )
        {
            if ( c.m_oncoming ) continue;
            const double gap = bridge.m_s - c.m_s;
            if ( gap > -10.0 && gap < 120.0 )
                target = std::min( target, smoothstepf( 45.0f, 120.0f, static_cast<float>( gap ) ) );
        }
        m_open = fresh ? target : approach( m_open, target, 0.8f, dt );
        m_open = std::min( m_open, bridgeOpenAhead( before ) );   // never up when the car arrives
        m_warning = m_open > 0.02f;
    }
    if ( m_warning || m_open > 0.02f )
    {
        traffic.m_openBridge = bridge.m_s;
        events.m_near = 1.0f - clampf( static_cast<float>( std::abs( before ) ) / 220.0f, 0.0f, 1.0f );
        m_bellIn -= dt;
        const bool moving = std::abs( m_open - was ) > 1e-5f || ( bridge.m_opensBehind && m_open < 0.05f );
        if ( moving && m_bellIn <= 0.0f && events.m_near > 0.0f )
        {
            m_bellIn = 0.55f;
            events.m_bell = true;
        }
    }
    return events;
}

const Mesh &HabitWatch::part( DrawE style, int which, float half )
{
    const int key = static_cast<int>( style ) * 10000 + which * 1000 + static_cast<int>( half * 10.0f );
    if ( const auto it = m_meshes.find( key ); it != m_meshes.end() ) return it->second;
    MeshBuilder m;
    const Color white{ 236, 236, 230, 255 }, dark{ 46, 46, 50, 255 }, red{ 214, 40, 34, 255 };
    Color       paint = white, deck{ 112, 104, 96, 255 };
    switch ( style )
    {
    case DrawE::BALANCE: paint = white; break;
    case DrawE::LIFT: paint = Color{ 122, 52, 44, 255 }; break;
    case DrawE::SWING: paint = Color{ 46, 96, 74, 255 }; break;
    case DrawE::BASCULE: paint = Color{ 92, 128, 152, 255 }; break;
    case DrawE::STEEL: paint = Color{ 150, 66, 44, 255 }, deck = Color{ 78, 80, 86, 255 }; break;
    case DrawE::PALACE: paint = Color{ 116, 158, 140, 255 }, deck = Color{ 92, 92, 98, 255 }; break;
    case DrawE::NONE: break;
    }
    const bool two = style == DrawE::BASCULE || style == DrawE::STEEL || style == DrawE::PALACE;
    const float side = half + 0.25f;
    if ( which == LEAF )
    {
        const float len = two ? LeafLength * 0.5f : LeafLength;
        const float mid = style == DrawE::SWING ? 0.0f : len * 0.5f;
        m.box( { 0, DeckTop - 0.12f, mid }, { side, 0.12f, len * 0.5f }, deck );
        // Girders along both edges with rails on them; a steel bridge's are deep trusses.
        const float high = style == DrawE::STEEL ? 1.1f : 0.6f;
        for ( float x : { -side, side } )
        {
            m.box( { x, DeckTop + 0.12f, mid }, { 0.16f, 0.22f, len * 0.5f }, paint );
            m.box( { x, DeckTop + high + 0.35f, mid }, { 0.07f, 0.07f, len * 0.5f }, paint );
            for ( float z = mid - len * 0.5f + 0.2f; z <= mid + len * 0.5f; z += 1.5f )
                m.box( { x, DeckTop + ( high + 0.35f ) * 0.5f, z }, { 0.05f, ( high + 0.35f ) * 0.5f, 0.05f }, paint );
        }
    }
    else if ( which == BEAMS )
    {
        // The balance: two beams over the whole leaf and behind the portal, their weight at the far end, the chains.
        for ( float x : { -side - 0.45f, side + 0.45f } )
        {
            m.box( { x, 0, 1.6f }, { 0.2f, 0.22f, 6.2f }, white );
            m.tube( { x, 0, 7.6f }, { x, -4.9f, LeafLength - 0.4f }, 0.07f, 4, dark );
        }
        m.box( { 0, 0, -4.3f }, { side + 0.7f, 0.4f, 0.5f }, dark );
        m.box( { 0, 0, 7.6f }, { side + 0.6f, 0.14f, 0.14f }, white );
    }
    else if ( which == FRAME )
    {
        // The frame stands about the middle of the span.
        const float end = 0.5f * LeafLength;
        if ( style == DrawE::BALANCE )
            for ( float x : { -side - 0.45f, side + 0.45f } )
                m.box( { x, 2.55f, end }, { 0.26f, 2.55f, 0.26f }, white );
        if ( style == DrawE::LIFT )
            for ( float z : { -end - 0.3f, end + 0.3f } )
            {
                for ( float x : { -side - 0.6f, side + 0.6f } )
                {
                    m.box( { x, 3.9f, z }, { 0.32f, 3.9f, 0.32f }, paint );
                    m.box( { x, 7.95f, z }, { 0.5f, 0.2f, 0.5f }, dark );
                }
                m.box( { 0, 7.4f, z }, { side + 0.6f, 0.18f, 0.18f }, paint );
            }
        if ( two )
            for ( float z : { -end - 0.7f, end + 0.7f } )
                for ( float x : { -side - 0.9f, side + 0.9f } )
                {
                    if ( style == DrawE::PALACE )
                    {
                        m.cylinder( { x, 0, z }, 0.3f, 0.16f, 3.2f, 8, Color{ 62, 66, 70, 255 } );
                        m.blob( { x, 3.6f, z }, { 0.34f, 0.44f, 0.34f }, Color{ 252, 226, 150, 255 }, 3, 0.02f, Mat{ 0.8f, 0.3f } );
                        m.box( { x, 4.15f, z }, { 0.22f, 0.1f, 0.22f }, Color{ 196, 164, 82, 255 } );
                    }
                    else
                    {
                        // The bridge keeper's side: a squat tower of stone at each corner.
                        const float high = style == DrawE::STEEL ? 4.2f : 1.6f;
                        m.box( { x + ( x < 0 ? -0.5f : 0.5f ), high * 0.5f, z }, { 0.8f, high * 0.5f, 0.8f },
                               Color{ 168, 158, 142, 255 } );
                        m.box( { x + ( x < 0 ? -0.5f : 0.5f ), high + 0.18f, z }, { 0.95f, 0.18f, 0.95f }, paint );
                    }
                }
        // The posts of the warning lamps, striped, well before the deck.
        for ( float z : { -end - 2.6f, end + 2.6f } )
            for ( float x : { -half - 0.4f, half + 0.4f } )
            {
                for ( int k = 0; k < 6; ++k )
                    m.box( { x, 0.2f + 0.4f * static_cast<float>( k ), z }, { 0.09f, 0.2f, 0.09f }, k % 2 ? red : white );
                m.box( { x, 2.65f, z }, { 0.34f, 0.24f, 0.08f }, dark );
                for ( float dx : { -0.17f, 0.17f } )
                    m.box( { x + dx, 2.65f, z - 0.09f }, { 0.12f, 0.12f, 0.02f }, Color{ 90, 24, 22, 255 } );
            }
    }
    else
    {
        // One lamp of each pair, lit: the left ones or the right ones.
        const float end = 0.5f * LeafLength, dx = which == LAMPS ? -0.17f : 0.17f;
        for ( float x : { -half - 0.4f, half + 0.4f } )
            m.box( { x + dx, 2.65f, -end - 2.73f }, { 0.14f, 0.14f, 0.03f }, Color{ 255, 66, 46, 255 }, Mat{ 1.0f, 0.0f } );
    }
    return m_meshes.emplace( key, m.upload() ).first->second;
}

void HabitWatch::draw( const Track &track, const Models &models, float time, std::vector<ScenePiece> &out )
{
    if ( !m_has ) return;
    const double s = m_bridge.m_s;
    if ( static_cast<long>( ( s + 40.0 ) / SegmentLength ) >= track.endIndex() ||
         static_cast<long>( ( s - 40.0 ) / SegmentLength ) < track.firstIndex() )
        return;
    const TrackFrame f = track.frameAt( s );
    const float      yaw = f.m_heading, half = f.m_halfWidth + RumbleWidth;
    const DrawE      style = m_bridge.m_style;
    const bool       two = style == DrawE::BASCULE || style == DrawE::STEEL || style == DrawE::PALACE;
    const float      end = 0.5f * LeafLength;
    auto             piece = [&]( int which, double at, float y, float turn, float pitch )
    {
        const Mesh &mesh = part( style, which, half );
        out.push_back( { &mesh, track.pointAt( at, 0.0f, y ), turn, pitch } );
    };
    // The deck's slope with the road, as if it lay there.
    const float slope = std::atan( f.m_grade );
    switch ( style )
    {
    case DrawE::LIFT: piece( LEAF, s - end, m_open * 4.6f, yaw, slope ); break;
    case DrawE::SWING: piece( LEAF, s, 0.0f, yaw + m_open * PI * 0.47f, 0.0f ); break;
    case DrawE::BALANCE:
        piece( LEAF, s + end, 0.0f, yaw + PI, m_open * 1.15f - slope );
        piece( BEAMS, s + end, 5.1f, yaw + PI, m_open * 1.15f - slope );
        break;
    default:
        piece( LEAF, s - end, 0.0f, yaw, m_open * 1.2f + slope );
        piece( LEAF, s + end, 0.0f, yaw + PI, m_open * 1.2f - slope );
        break;
    }
    piece( FRAME, s, 0.0f, yaw, two ? 0.0f : slope );
    if ( m_warning ) piece( std::fmod( time, 0.8f ) < 0.4f ? LAMPS : LAMPS2, s, 0.0f, yaw, slope );
    // The boat: under the raised deck, and away along the canal as it comes down.
    if ( m_open < 0.01f && !m_bridge.m_opensBehind ) return;
    if ( !m_boat.vaoId )
    {
        const int which = landmarkByName( "CANAL_SLOOP" );
        if ( which < 0 ) return;
        m_boat = models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( which ) ).upload();
    }
    float across = lerpf( 34.0f, half * 0.4f, m_open );
    if ( m_bridge.m_opensBehind )
    {
        if ( m_openFor <= 0.0f ) return;
        across = -26.0f + std::min( 56.0f, m_openFor * 5.0f );
    }
    Vec3d at = track.pointAt( s, across, 0.0f );
    at.m_y -= 0.25;
    out.push_back( { &m_boat, at, yaw + PI * 0.5f, 0.0f, 0.8f } );
}

}   // namespace sunstreak
