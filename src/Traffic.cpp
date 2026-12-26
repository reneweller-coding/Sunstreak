/**
 * @file Traffic.cpp
 * @brief Traffic driving, overtakes, near misses, collisions and flying cones.
 * @author Rene Weller
 */
#include "Traffic.h"
#include "Audio.h"
#include "Data.h"
#include "Drives.h"
#include "Tractors.h"
#include "Everyday.h"
#include "Local.h"
#include "Riders.h"
#include "RoadHabits.h"

#include <algorithm>
#include <cstdlib>

namespace sunstreak
{

/**
 * @brief Whether a lane is closed somewhere ahead.
 * @param[in] track     the road
 * @param[in] s         from here
 * @param[in] lane      the lane
 * @param[in] distance  how far to look
 * @return true if roadworks close it
 */
bool laneClosedAhead( const Track &track, double s, int lane, double distance )
{
    const long first = static_cast<long>( s / SegmentLength );
    const long last = static_cast<long>( ( s + distance ) / SegmentLength );
    for ( long i = first; i <= last; ++i )
        if ( track.segment( i ).m_blockedLanes & ( 1u << lane ) ) return true;
    return false;
}

namespace
{

/**
 * @brief Whether a motorway runs anywhere along a stretch.
 * @param[in] track  the road
 * @param[in] from   from here
 * @param[in] to     to here
 * @return true if it does
 */
bool motorwayAlong( const Track &track, double from, double to )
{
    for ( double s = from; s <= to; s += SegmentLength )
        if ( track.segment( static_cast<long>( s / SegmentLength ) ).motorway() ) return true;
    return false;
}

/**
 * @brief Whether a vehicle belongs on a motorway: no tractors, nothing slow (mopeds, rickshaws, carts, trams), of the
 *        two-wheelers only the touring motorcycles.
 * @param[in] vm  its model
 * @return true if it does
 */
bool fitsMotorway( const VehicleModel &vm )
{
    if ( vm.m_tractor >= 0 || vm.m_harvest ) return false;
    if ( vm.m_twoWheeler ) return vm.m_group;
    return vm.m_pace >= 0.75f;
}

/**
 * @brief The data shape behind a traffic model of the shapes that drive.
 * @param[in] models  the models
 * @param[in] model   the traffic model
 * @return the shape, or nullptr (not one of them)
 */
const DataShape *shapeOf( const Models &models, int model )
{
    const auto &signatures = signatureShapes();
    for ( size_t s = 0; s < models.m_signatureModel.size() && s < signatures.size(); ++s )
    {
        const std::vector<int> &paints = models.m_signatureModel[s];
        if ( std::find( paints.begin(), paints.end(), model ) != paints.end() )
            return &dataShapes()[static_cast<size_t>( signatures[s].m_shape )];
    }
    return nullptr;
}

/**
 * @brief Whether a data shape has a line that begins with a word.
 * @param[in] shape  the shape (may be nullptr)
 * @param[in] word   the word, with the blank behind it
 * @return true if it has
 */
bool hasLine( const DataShape *shape, const char *word )
{
    return shape && std::any_of( shape->m_lines.begin(), shape->m_lines.end(),
                                 [&]( std::string_view l ) { return l.rfind( word, 0 ) == 0; } );
}

/**
 * @brief Whether something is strapped on behind a rider that no `load` line says: what stands between the person and
 *        the machine (buildDriven() takes it off the bare machine).
 * @param[in] shape  a two-wheeler's shape (may be nullptr)
 * @return true if there is
 */
bool strappedOn( const DataShape *shape )
{
    if ( !shape ) return false;
    bool rider = false;
    for ( std::string_view l : shape->m_lines )
    {
        rider = rider || l.rfind( "person ", 0 ) == 0;
        if ( rider && ( l.rfind( "box ", 0 ) == 0 || l.rfind( "blob ", 0 ) == 0 ) ) return true;
    }
    return false;
}

/**
 * @brief What a two-wheeler weighs with who and what is on it: a cargo bike little, a touring machine much.
 * @param[in] vm     its model
 * @param[in] shape  its data shape (nullptr: one of the scooters built in code)
 * @return kg
 */
float twoWheelerMass( const VehicleModel &vm, const DataShape *shape )
{
    const float machine = vm.m_ridden                      ? vm.m_mass   // an everyday one knows its own
                          : hasLine( shape, "bicycle " )   ? 110.0f
                          : hasLine( shape, "motorbike " ) ? ( vm.m_group ? 320.0f : 220.0f )
                                                           : ScooterMass;
    return machine + ( vm.m_pillion ? 70.0f : 0.0f ) + ( vm.m_load ? 25.0f : 0.0f );
}

/**
 * @brief Dresses a thrown rider as they sat on their machine: the `person` line of the shape says who and in what.
 * @param[in]     shape  the two-wheeler's shape
 * @param[in]     which  0 the one in front, 1 the one behind
 * @param[in,out] look   the look, picked for the place
 */
void dressAsRidden( const DataShape &shape, int which, Look &look )
{
    for ( std::string_view line : shape.m_lines )
    {
        if ( line.rfind( "person ", 0 ) != 0 || which-- > 0 ) continue;
        const std::vector<std::string> w = splitLine( std::string( line ), ' ' );
        auto colour = []( const std::string &word )
        {
            const unsigned long v = std::strtoul( word.c_str(), nullptr, 16 );
            return Color{ static_cast<unsigned char>( ( v >> 16 ) & 255 ),
                          static_cast<unsigned char>( ( v >> 8 ) & 255 ), static_cast<unsigned char>( v & 255 ), 255 };
        };
        look.m_female = std::find( w.begin(), w.end(), "woman" ) != w.end();
        look.m_old = false;
        look.m_full = FullE::NONE;
        look.m_extras = 0;
        look.m_head = HeadE::NONE;   // a helmet or their own hair
        if ( look.m_female )
            look.m_beard = BeardE::NONE;
        else
            look.m_longHair = false;
        for ( size_t i = 1; i + 1 < w.size(); ++i )
        {
            if ( w[i] == "skin" ) look.m_skin = colour( w[i + 1] );
            if ( i + 2 >= w.size() ) continue;
            if ( w[i] == "top" )
            {
                look.m_top = w[i + 1] == "tshirt" ? TopE::TSHIRT : w[i + 1] == "jacket" ? TopE::JACKET : TopE::SHIRT;
                look.m_topColor = colour( w[i + 2] );
            }
            if ( w[i] == "bottom" )
            {
                look.m_bottom = w[i + 1] == "shorts"  ? BottomE::SHORTS
                                : w[i + 1] == "skirt" ? BottomE::SKIRT
                                                      : BottomE::TROUSERS;
                look.m_bottomColor = colour( w[i + 2] );
            }
        }
        // Another look, another figure.
        uint64_t key = look.m_key;
        for ( const Color &c : { look.m_skin, look.m_topColor, look.m_bottomColor } )
            key = hash64( key * 31 + c.r * 65536u + c.g * 256u + c.b );
        look.m_key = hash64( key + ( look.m_female ? 2u : 1u ) );
        return;
    }
}

}   // namespace

DrivePlace drivePlace( const BiomeDef &place, BiomeE id, bool wide )
{
    DrivePlace out;
    out.m_is = place.m_is;
    out.m_is.m_key = static_cast<int>( id );
    if ( !place.m_country ) out.m_is.m_fleet = -1;
    out.m_town = wide || builtUp( place );
    out.m_park = place.m_park != ParkE::NONE;
    return out;
}

namespace
{

/**
 * @brief Draws one of the picks by its share, and one of its paints.
 * @param[in]     models  the models
 * @param[in]     picks   the shapes and their shares
 * @param[in]     most    what the draw runs to (more than the shares together: at times none)
 * @param[in,out] rng     the dice
 * @return the traffic model, or -1
 */
int drawPick( const Models &models, const std::vector<SignaturePick> &picks, float most, Rng &rng )
{
    float at = rng.range( 0.0f, most );
    for ( const SignaturePick &p : picks )
    {
        if ( at < p.m_share )
        {
            const size_t i = static_cast<size_t>( p.m_signature );
            if ( i >= models.m_signatureModel.size() || models.m_signatureModel[i].empty() ) return -1;
            const std::vector<int> &paints = models.m_signatureModel[i];
            return paints[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( paints.size() ) - 1 ) )];
        }
        at -= p.m_share;
    }
    return -1;
}

/**
 * @brief The sum of the picks' shares.
 * @param[in] picks  the picks
 * @return it
 */
float sharesOf( const std::vector<SignaturePick> &picks )
{
    float all = 0.0f;
    for ( const SignaturePick &p : picks ) all += p.m_share;
    return all;
}

}   // namespace

int signaturePick( const Models &models, const DrivePlace &place, Rng &rng, bool always )
{
    const std::vector<SignaturePick> picks = signatureMix( place );
    if ( picks.empty() ) return -1;
    return drawPick( models, picks, always ? sharesOf( picks ) : 100.0f, rng );
}

int lorryPick( const Models &models, const DrivePlace &place, Rng &rng )
{
    const std::vector<SignaturePick> picks = lorryMix( place );
    if ( picks.empty() ) return -1;
    return drawPick( models, picks, sharesOf( picks ), rng );
}

bool trailNext( TrailMark &last, double s, float x, float yaw, float piece, TrailMark &from )
{
    const double ds = s - last.m_s;
    const float  dx = x - last.m_x;
    const float  dist = std::sqrt( static_cast<float>( ds * ds ) + dx * dx );
    if ( !last.m_on || dist > TrailBreak )
    {   // It begins here (or the vehicle was moved).
        last = { s, x, yaw, true };
        return false;
    }
    if ( dist < piece ) return false;
    const float k = piece / dist;
    from = last;
    last.m_s += ds * static_cast<double>( k );
    last.m_x += dx * k;
    last.m_yaw += std::remainder( yaw - last.m_yaw, Tau ) * k;
    return true;
}

void Traffic::reset( uint64_t seed, double startS )
{
    m_cleared.clear();
    m_ploughStage = -1;
    m_ploughAhead = m_ploughNext = 0.0;
    m_cars.clear();
    m_obstacles.clear();
    m_sites.clear();
    m_workers.clear();
    m_siteAt = -1;
    m_worksSeed = seed ^ 0x3087C5ull;
    m_rng = Rng( seed ^ 0x7AFF1Cull );
    m_spawnS = startS + 120.0;
    m_kerbS = startS + 40.0;
    m_scanned = 0;
    m_sirenS = startS + static_cast<double>( m_rng.range( 1500.0f, 5000.0f ) );
    m_rngOncoming = Rng( seed ^ 0x0C0111E5ull );
    m_oncomingDue = 0.0;
    m_spawnThin = 1.0f;
    m_riders.clear();
    m_debris.clear();
    m_rngCrash = Rng( seed ^ 0xC4A54ull );
    m_packs.clear();
    m_wanted.clear();
    m_forced = ForcedPack{};
    m_standing = false;
    m_packCount = 0;
    m_packNext = -1;
    m_rngPack = Rng( seed ^ 0xC1B5ull );
    m_packDue = m_rngPack.range( 0.15f, 1.0f );
    m_convoys.clear();
    m_convoyCount = 0;
    m_customSeed = hash64( seed ^ 0xC057ull );
    m_nextWedding = startS + 1000.0 + static_cast<double>( m_customSeed % 14000 );
}

CrashBody Traffic::body( const TrafficCar &c, const Models &models ) const
{
    const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
    CrashBody           b;
    b.m_s = c.m_s;
    b.m_x = c.m_x;
    b.m_yaw = c.m_animal ? 0.0f : c.m_yaw;   // an animal's length and width already lie as it walks
    b.m_vs = c.m_animal ? c.m_speed : c.along();
    b.m_vx = c.m_state == WreckE::DRIVES ? c.m_vx + c.m_shove : c.m_vx;
    b.m_spin = c.m_state == WreckE::LOOSE ? c.m_spin : 0.0f;
    b.m_halfLength = c.m_length * 0.5f;
    b.m_halfWidth = c.m_down ? 0.5f : c.m_width * 0.5f * 0.92f;
    b.m_mass = c.m_animal ? animalMass( vm.m_animal )
               : vm.m_twoWheeler ? twoWheelerMass( vm, shapeOf( models, c.m_model ) )
               : vm.m_mass > 0.0f ? vm.m_mass
                                  : crashMass( vm.m_length, vm.m_width, vm.m_truck, vm.m_twoWheeler );
    return b;
}

void Traffic::struck( TrafficCar &c, const CrashBody &after, float dvs, float dvx, const Track &track,
                      const Models &models )
{
    const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
    const float         change = std::sqrt( dvs * dvs + dvx * dvx );
    const float         dir = c.m_oncoming ? -1.0f : 1.0f;
    c.m_s = after.m_s;
    c.m_x = after.m_x;
    if ( c.m_animal )
    {
        // Shoved by its mass, and off it runs (no tumbling animals).
        c.m_speed = clampf( c.m_speed + dvs, -5.0f, 8.0f );
        c.m_shove = clampf( c.m_shove + dvx, -6.0f, 6.0f );
        const float way = std::abs( dvx ) > 0.3f ? dvx : c.m_vx;
        c.m_vx = std::copysign( std::max( std::abs( c.m_vx ), 4.5f ), way );
        c.m_yaw = c.m_vx > 0.0f ? Tau * 0.25f : -Tau * 0.25f;
        c.m_wait = 0.0f;
        c.m_waited = true;
        return;
    }
    if ( vm.m_twoWheeler && !c.m_down )
    {
        // A brush is a wobble; a knock is sometimes saved; more and it falls.
        if ( change > 2.2f || ( change > 1.2f && m_rngCrash.chance( 0.5f ) ) )
        {
            fall( c, after, dvs, dvx, track, models );
            return;
        }
    }
    if ( vm.m_truck )
    {
        // A lorry or a bus hardly moves: it brakes (and honks).
        c.m_speed = std::max( 0.0f, c.m_speed + dvs * dir );
        c.m_shove += dvx * 0.5f;
        if ( change > 0.3f ) c.m_stun = 2.5f;
    }
    else if ( ( c.m_state != WreckE::DRIVES && ( change > 0.5f || c.m_state == WreckE::LOOSE ) ) ||
              ( !vm.m_twoWheeler && change >= LooseChange ) )
    {
        c.m_state = WreckE::LOOSE;
        const float cap = c.m_down ? FallenSpeed : TakenSpeed;
        const float took = std::sqrt( after.m_vs * after.m_vs + after.m_vx * after.m_vx );
        const float keep = took > cap ? cap / took : 1.0f;
        c.m_speed = after.m_vs * keep * dir;
        c.m_vx = after.m_vx * keep;
        c.m_spin = clampf( after.m_spin, -7.0f, 7.0f );
        c.m_shove = 0.0f;
        c.m_signal = 0;
        c.m_overtake = 0;
    }
    else if ( c.m_state == WreckE::DRIVES )
    {
        // A light touch: shoved aside while its driver steers back.
        c.m_speed = std::max( 0.0f, c.m_speed + dvs * dir );
        c.m_shove = clampf( c.m_shove + dvx, -5.0f, 5.0f );
    }
    c.m_damage = std::max( c.m_damage, change / 12.0f );
}

void Traffic::fall( TrafficCar &c, const CrashBody &after, float dvs, float dvx, const Track &track,
                    const Models &models )
{
    const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
    const float         before = c.along();
    const float         way = std::abs( dvx ) > 0.2f ? ( dvx > 0.0f ? 1.0f : -1.0f ) : m_rngCrash.sign();
    c.m_state = WreckE::LOOSE;
    c.m_down = true;
    c.m_damage = 1.0f;
    // Not every one falls alike: one only goes down and scrapes, one turns over its side with two hops, one is thrown
    // off to the side. All of them leave the car's way sideways, more or less quickly.
    const int how = m_rngCrash.rangeInt( 0, 2 );
    c.m_fallTo = how == 1 ? way * ( Tau + 1.4f ) : way * 1.4f;
    c.m_vh = how == 0 ? 0.0f : how == 1 ? m_rngCrash.range( 1.9f, 2.6f ) : m_rngCrash.range( 1.7f, 2.1f );
    c.m_bounce = how == 1 ? 1 : 0;
    c.m_hop = 0.0f;
    const float across = how == 2 ? m_rngCrash.range( 5.0f, 7.0f )
                         : how == 1 ? m_rngCrash.range( 3.5f, 5.0f )
                                    : m_rngCrash.range( 2.5f, 4.0f );
    const float room = std::sqrt( FallenSpeed * FallenSpeed - across * across );
    c.m_speed = clampf( after.m_vs, -room, room ) * ( c.m_oncoming ? -1.0f : 1.0f );
    c.m_vx = way * across;
    c.m_spin = clampf( after.m_spin + way * m_rngCrash.range( 1.0f, 3.5f ), -6.0f, 6.0f );
    c.m_shove = 0.0f;
    c.m_signal = 0;

    const BiomeDef &place = biomeDef( track.stageBiome( track.stageAt( c.m_s ) ) );
    LookContext     ctx;
    ctx.m_country = place.m_country;
    ctx.m_region = place.m_region;
    ctx.m_place = place.m_is.m_key;
    if ( place.m_country ) ctx.m_fleet = countryInfo( place.m_country ).m_fleet;
    // A rider is a grown-up, whatever the place's clothes are picked from.
    auto rider = [&]()
    {
        Look look = pickLook( ctx, m_rngCrash.next() );
        look.m_child = false;
        look.m_carry = CarryE::NONE;
        look.m_umbrella = false;
        return look;
    };
    const DataShape *shape = shapeOf( models, c.m_model );
    Rider            r;
    r.m_look = vm.m_ridden ? vm.m_rides[0] : rider();   // an everyday rider comes off as they sat on it
    if ( vm.m_shirt.a )
    {
        // The shirt they rode in.
        r.m_look.m_topColor = vm.m_shirt;
        r.m_look.m_key = hash64( r.m_look.m_key + static_cast<uint64_t>( vm.m_shirt.r ) * 65536u + vm.m_shirt.g );
    }
    if ( shape ) dressAsRidden( *shape, 0, r.m_look );
    r.m_helmeted = vm.m_helmet.a != 0;
    r.m_helmet = vm.m_helmet;
    if ( r.m_helmeted ) r.m_look.m_head = HeadE::NONE;
    r.m_look.m_key = hash64( r.m_look.m_key + static_cast<uint64_t>( r.m_look.m_head ) );
    r.m_s = c.m_s;
    r.m_x = c.m_x;
    r.m_vs = before + dvs * 0.9f;
    r.m_vx = dvx * 0.9f + way * m_rngCrash.range( 0.6f, 1.8f );
    const float speed = std::sqrt( r.m_vs * r.m_vs + r.m_vx * r.m_vx );
    if ( speed > RiderSpeed )
    {
        r.m_vs *= RiderSpeed / speed;
        r.m_vx *= RiderSpeed / speed;
    }
    r.m_vh = m_rngCrash.range( 1.2f, 1.8f );
    r.m_air = r.m_h;
    r.m_lieAngle = -Tau * 0.25f;   // on their back
    m_riders.push_back( r );
    if ( vm.m_pillion )
    {   // The one behind comes off too, a little behind and to the other side.
        Rider second = r;
        second.m_look = vm.m_ridden ? vm.m_rides[1] : rider();
        if ( vm.m_shirt2.a ) second.m_look.m_topColor = vm.m_shirt2;
        if ( shape ) dressAsRidden( *shape, 1, second.m_look );
        second.m_helmeted = vm.m_helmet2.a != 0;
        second.m_helmet = vm.m_helmet2;
        if ( second.m_helmeted ) second.m_look.m_head = HeadE::NONE;
        second.m_look.m_key = hash64( second.m_look.m_key + static_cast<uint64_t>( second.m_look.m_head ) );
        second.m_s = r.m_s - 0.5;
        second.m_vs = r.m_vs * 0.75f;
        second.m_vx = r.m_vx - way * 1.3f;
        second.m_vh = r.m_vh * 0.8f;
        m_riders.push_back( second );
    }
    // The load off the rack: it tumbles, lies still and is gone with the other pieces.
    const bool strapped = !vm.m_load && strappedOn( shape );
    for ( int k = 0; ( vm.m_load || strapped ) && k < 3; ++k )
    {
        Debris d;
        d.m_s = c.m_s - 0.6;
        d.m_x = c.m_x;
        d.m_h = m_rngCrash.range( 0.8f, 1.2f );
        d.m_vs = before * 0.6f + m_rngCrash.range( -2.0f, 2.0f );
        d.m_vx = way * m_rngCrash.range( 1.0f, 3.5f );
        d.m_vh = m_rngCrash.range( 1.0f, 3.0f );
        d.m_rate = m_rngCrash.range( -9.0f, 9.0f );
        d.m_kind = static_cast<uint8_t>( 2 + ( vm.m_load ? vm.m_load : 1 + k ) );
        m_debris.push_back( d );
    }
    while ( m_debris.size() > DebrisMax ) m_debris.erase( m_debris.begin() );
}

void Traffic::throwRider( const Look &look, Color helmet, double s, float x, float vs, float vx )
{
    Rider r;
    r.m_player = true;
    r.m_look = look;
    r.m_helmeted = true;
    r.m_helmet = helmet;
    r.m_s = s;
    r.m_x = x;
    r.m_vs = std::min( vs, 1.8f * RiderSpeed );   // slides about as far as the machine: both stay in sight
    r.m_vx = clampf( vx, -3.0f, 3.0f );
    r.m_vh = 1.5f;
    r.m_air = r.m_h;
    r.m_lieAngle = -Tau * 0.25f;
    m_riders.push_back( r );
}

void Traffic::wreckStep( TrafficCar &c, float dt, const Track &track )
{
    const Segment &seg = track.segment( static_cast<long>( c.m_s / SegmentLength ) );
    const float    dir = c.m_oncoming ? -1.0f : 1.0f;
    const float    heading = c.m_oncoming ? Tau * 0.5f : 0.0f;
    c.m_siren = 0;   // what was hit is off its call: no lights, no siren, and nobody makes way for it
    if ( c.m_down )
    {
        // It turns over at a steady rate, hops, and what would sink into the road while upside down is held up.
        c.m_roll += clampf( c.m_fallTo - c.m_roll, -11.0f * dt, 11.0f * dt );
        if ( c.m_hop > 0.0f || c.m_vh > 0.0f )
        {
            c.m_vh -= 9.81f * dt;
            c.m_hop += c.m_vh * dt;
            if ( c.m_hop <= 0.0f )
            {
                c.m_hop = 0.0f;
                c.m_vh = c.m_bounce > 0 ? -c.m_vh * 0.75f : 0.0f;
                if ( c.m_bounce > 0 ) --c.m_bounce;
            }
        }
        c.m_lift = c.m_hop + std::max( 0.0f, -std::cos( c.m_roll ) );
    }
    if ( c.m_state == WreckE::LOOSE )
    {
        CrashBody b;
        b.m_s = c.m_s;
        b.m_x = c.m_x;
        b.m_yaw = c.m_yaw;
        b.m_vs = c.m_speed * dir;
        b.m_vx = c.m_vx;
        b.m_spin = c.m_spin;
        const float was = std::sqrt( b.m_vs * b.m_vs + b.m_vx * b.m_vx );
        const float friction = !c.m_down ? SlideFriction : was > BikeFastSpeed ? BikeSlideFast : BikeSlideSlow;
        bool        rests = crashSlide( b, friction * m_slideGrip, dt );
        if ( c.m_down )
        {
            // Its turning dies with its sliding: no spinning on the spot, no drifting on.
            const float is = std::sqrt( b.m_vs * b.m_vs + b.m_vx * b.m_vx );
            b.m_spin = was > 0.05f ? c.m_spin * is / was : 0.0f;
            rests = is < 0.05f && c.m_hop <= 0.0f && c.m_vh <= 0.0f && std::abs( c.m_fallTo - c.m_roll ) < 0.01f;
        }
        c.m_s = b.m_s;
        c.m_x = b.m_x;
        c.m_yaw = b.m_yaw;
        c.m_speed = b.m_vs * dir;
        c.m_vx = b.m_vx;
        c.m_spin = b.m_spin;
        const float edge = seg.m_halfWidth + 2.5f;
        if ( std::abs( c.m_x ) > edge )
        {
            c.m_x = std::copysign( edge, c.m_x );
            c.m_vx = 0.0f;
        }
        // Nothing slides through a barrier into the other carriageway.
        if ( seg.m_median != MedianE::NONE )
        {
            const float side = static_cast<float>( c.m_oncoming ? -seg.m_ownSide : seg.m_ownSide );
            const float wall = seg.medianClear( c.m_width * 0.5f );
            if ( c.m_x * side < wall )
            {
                c.m_x = side * wall;
                c.m_vx = 0.0f;
            }
        }
        if ( rests )
        {
            c.m_state = WreckE::RESTS;
            c.m_speed = c.m_vx = c.m_spin = 0.0f;
            c.m_rest = m_rngCrash.range( 4.0f, 7.0f );
        }
    }
    else if ( c.m_state == WreckE::RESTS )
    {
        c.m_speed = c.m_vx = 0.0f;
        // Little damage and not turned round: after a while it drives on. Else it stays until it is left behind.
        if ( !c.m_down && c.m_damage < 0.7f && std::cos( c.m_yaw - heading ) > 0.1f )
        {
            c.m_rest -= dt;
            if ( c.m_rest <= 0.0f ) c.m_state = WreckE::RECOVERS;
        }
    }
    else
    {
        // Back into its lane, slowly at first.
        const float err = std::remainder( heading - c.m_yaw, Tau );
        c.m_yaw += clampf( err, -0.7f * dt, 0.7f * dt );
        c.m_speed = std::min( std::max( 0.0f, c.m_speed ) + 1.2f * dt, std::max( 4.0f, c.m_cruise * 0.5f ) );
        c.m_s += static_cast<double>( dir * c.m_speed * std::cos( err ) * dt );
        const int   lane = seg.laneAt( c.m_x );
        const float dx = seg.laneX( lane ) - c.m_x;
        c.m_vx = clampf( dx, -1.2f, 1.2f ) * std::min( 1.0f, c.m_speed / 3.0f );
        c.m_x += c.m_vx * dt;
        if ( std::abs( err ) < 0.05f && std::abs( dx ) < 0.5f )
        {
            c.m_state = WreckE::DRIVES;
            c.m_damage = 0.0f;
            c.m_signalWait = 0.0f;
            c.m_lanes = static_cast<uint8_t>( seg.m_lanes );
        }
    }
    c.m_lane = std::abs( c.m_x ) < seg.m_halfWidth + 0.3f ? seg.laneAt( c.m_x ) : -1;
    c.m_braking = false;
    if ( c.m_hitTimer > 0.0f ) c.m_hitTimer -= dt;
}

void Traffic::collide( float dt, const Track &track, const Models &models, TrafficEvents &ev )
{
    for ( size_t i = 0; i < m_cars.size(); ++i )
    {
        if ( m_cars[i].m_state == WreckE::DRIVES || m_cars[i].m_swim ) continue;
        for ( size_t j = 0; j < m_cars.size(); ++j )
        {
            TrafficCar &a = m_cars[i], &b = m_cars[j];
            if ( j == i || b.m_swim || b.m_gone || ( b.m_state != WreckE::DRIVES && j < i ) ) continue;
            if ( std::abs( a.m_s - b.m_s ) > 0.5 * static_cast<double>( a.m_length + b.m_length ) + 1.0 ) continue;
            CrashBody    ba = body( a, models ), bb = body( b, models );
            CrashContact c;
            if ( !crashContact( ba, bb, c, dt ) ) continue;
            const CrashImpulse hit = crashResolve( ba, bb, c );
            const double       at = ba.m_s + static_cast<double>( c.m_ps );
            const float        across = ba.m_x + c.m_px;
            struck( a, ba, hit.m_dvsA, hit.m_dvxA, track, models );
            struck( b, bb, hit.m_dvsB, hit.m_dvxB, track, models );
            if ( hit.m_closing > 2.0f )
                note( CrashEvent{ at, across, std::max( hit.changeA(), hit.changeB() ),
                                  a.m_down || b.m_down ? CrashKindE::SCOOTER : CrashKindE::CAR },
                      bb.m_vs, ev );
        }
    }
}

void Traffic::note( const CrashEvent &e, float vs, TrafficEvents &ev )
{
    ev.m_crashes.push_back( e );
    if ( e.m_strength < 4.0f || e.m_kind == CrashKindE::ANIMAL ) return;
    const int count = std::min( 6, 1 + static_cast<int>( e.m_strength / 4.0f ) );
    for ( int k = 0; k < count; ++k )
    {
        Debris d;
        d.m_s = e.m_s;
        d.m_x = e.m_x;
        d.m_h = m_rngCrash.range( 0.4f, 0.9f );
        d.m_vs = vs + m_rngCrash.range( -3.0f, 6.0f );
        d.m_vx = m_rngCrash.range( -4.0f, 4.0f );
        d.m_vh = m_rngCrash.range( 1.5f, 4.5f );
        d.m_rate = m_rngCrash.range( -14.0f, 14.0f );
        d.m_kind = static_cast<uint8_t>( m_rngCrash.rangeInt( 0, 2 ) );
        m_debris.push_back( d );
    }
    while ( m_debris.size() > DebrisMax ) m_debris.erase( m_debris.begin() );
}

void Traffic::ridersStep( float dt, const Track &track, const PlayerCar &player, const PlayerCar *second )
{
    const double leadS = second ? std::max( player.m_s, second->m_s ) : player.m_s;
    const double trailS = second ? std::min( player.m_s, second->m_s ) : player.m_s;
    for ( Rider &r : m_riders )
    {
        const Segment &seg = track.segment( static_cast<long>( r.m_s / SegmentLength ) );
        // Each car in turn moves whoever is in its way.
        const auto aside = [&]( const PlayerCar &who )
        {
        const double   ds = r.m_s - who.m_s;
        const float    dx = r.m_x - who.m_x;
        // Where the car stands or only rolls, whoever is on the road there is moved clear of it, sideways: nobody lies
        // under it. (The car may stand across the road after a spin.)
        const bool slow = std::abs( who.m_speed ) < RiderPushSpeed;
        if ( slow && !who.m_airborne && r.m_state != RiderStateE::FLIES && !r.m_player )
        {
            const float c = std::abs( std::cos( who.m_yawVisual ) ), s = std::abs( std::sin( who.m_yawVisual ) );
            const float halfL = 0.5f * ( c * who.m_spec.m_length + s * who.m_spec.m_width );
            const float halfW = 0.5f * ( s * who.m_spec.m_length + c * who.m_spec.m_width );
            // A lying body reaches farther than a standing one.
            const bool  flat = !r.upright();
            const float need = halfW + ( flat ? 0.8f : 0.35f );
            if ( std::abs( ds ) < static_cast<double>( halfL + ( flat ? 0.95f : 0.3f ) ) && std::abs( dx ) < need )
            {
                float way = dx >= 0.0f ? 1.0f : -1.0f;
                if ( std::abs( who.m_x + way * need ) > seg.m_halfWidth + 2.0f ) way = -way;
                const float to = who.m_x + way * need;
                r.m_x += clampf( to - r.m_x, -RiderPush * dt, RiderPush * dt );
            }
        }
        if ( !slow && !who.m_airborne && !r.m_player && r.m_state != RiderStateE::FLIES &&
             r.m_state != RiderStateE::SLIDES &&
             std::abs( ds ) < static_cast<double>( who.m_spec.m_length ) * 0.5 + 0.8 &&
             std::abs( dx ) < who.m_spec.m_width * 0.5f + 0.35f )
        {
            // Out of the car's way with a hop: nobody is ever hurt.
            r.m_state = RiderStateE::FLIES;
            r.m_vx = ( dx >= 0.0f ? 1.0f : -1.0f ) * 4.0f;
            r.m_vs = std::min( 5.0f, who.m_speed * 0.3f );
            r.m_vh = 2.0f;
            r.m_air = r.m_h;
            r.m_stride = 0.0f;
        }
        };
        aside( player );
        if ( second ) aside( *second );
        switch ( r.m_state )
        {
        case RiderStateE::FLIES:
        case RiderStateE::SLIDES:
        {
            const float speed = std::sqrt( r.m_vs * r.m_vs + r.m_vx * r.m_vx );
            // Head over heels while fast, then down flat: onto their back at the next turn that brings them there.
            const float flat = r.m_lieAngle + Tau * std::round( ( r.m_angle - r.m_lieAngle ) / Tau );
            if ( speed > 3.5f )
                r.m_angle -= 1.1f * speed * dt;
            else
                r.m_angle = approach( r.m_angle, flat, 10.0f, dt );
            if ( r.m_state == RiderStateE::FLIES )
            {
                r.m_vh -= 9.81f * dt;
                r.m_air += r.m_vh * dt;
                if ( r.m_air <= RiderRest && r.m_vh < 0.0f )
                {
                    r.m_air = RiderRest;
                    r.m_state = RiderStateE::SLIDES;
                }
            }
            else
            {
                const float k = speed > 1e-3f ? std::max( 0.0f, speed - RiderSlide * m_slideGrip * dt ) / speed : 0.0f;
                r.m_vs *= k;
                r.m_vx *= k;
                if ( speed * k < 0.2f && std::abs( r.m_angle - flat ) < 0.1f )
                {
                    r.m_state = RiderStateE::LIES;
                    r.m_angle = r.m_lieAngle;
                    r.m_timer = r.m_player ? 0.1f : m_rngCrash.range( 1.5f, 2.2f );
                }
            }
            // A body turning over is held clear of the road.
            r.m_h = std::max( r.m_air, RiderRest + 0.75f * std::abs( std::cos( r.m_angle ) ) );
            r.m_s += static_cast<double>( r.m_vs * dt );
            r.m_x = clampf( r.m_x + r.m_vx * dt, -seg.m_halfWidth - 2.0f, seg.m_halfWidth + 2.0f );
            break;
        }
        case RiderStateE::LIES:
            r.m_timer -= dt;
            if ( r.m_timer <= 0.0f )
            {
                r.m_state = RiderStateE::RISES;
                r.m_timer = 0.0f;
            }
            break;
        case RiderStateE::RISES:
        {
            // Up onto the haunches, a moment there, then upright (the poses are the renderer's).
            r.m_timer += dt;
            const float k = std::min( 1.0f, r.m_timer / 0.3f );
            r.m_angle = r.m_lieAngle * ( 1.0f - k );
            r.m_h = lerpf( RiderRest, 0.9f, k );
            if ( r.m_timer >= RiderRise ) r.m_state = RiderStateE::WALKS;
            break;
        }
        case RiderStateE::WALKS:
        {
            const float side = r.m_x >= 0.0f ? 1.0f : -1.0f;
            r.m_h = 0.9f;
            r.m_angle = 0.0f;
            if ( r.m_player ) break;   // on their feet, about to get on again
            r.m_yaw = side * Tau * 0.25f;
            r.m_stride = 0.5f;
            r.m_x += side * 1.6f * dt;
            if ( std::abs( r.m_x ) >= seg.m_halfWidth + 0.7f )
            {
                r.m_state = RiderStateE::SHAKES;
                r.m_stride = 0.0f;
                r.m_timer = 4.0f;
            }
            break;
        }
        case RiderStateE::SHAKES:
            r.m_yaw = std::atan2( player.m_x - r.m_x, static_cast<float>( player.m_s - r.m_s ) );
            r.m_timer = std::max( 0.0f, r.m_timer - dt );
            break;
        }
    }
    std::erase_if( m_riders, [&]( const Rider &r )
                   { return r.m_s < trailS - 140.0 || r.m_s > leadS + 1700.0; } );
    for ( Debris &d : m_debris )
    {
        d.m_life += dt;
        d.m_vh -= 9.81f * dt;
        d.m_h += d.m_vh * dt;
        d.m_s += static_cast<double>( d.m_vs * dt );
        d.m_x += d.m_vx * dt;
        d.m_angle += d.m_rate * dt;
        if ( d.m_h < 0.05f && d.m_vh < 0.0f )
        {
            d.m_h = 0.05f;
            d.m_vh = d.m_vh < -1.0f ? -d.m_vh * 0.35f : 0.0f;
            d.m_vs *= 0.7f;
            d.m_vx *= 0.7f;
            d.m_rate *= 0.6f;
        }
    }
    std::erase_if( m_debris, []( const Debris &d ) { return d.m_life > DebrisLife; } );
}

void Traffic::crashNow( int kind, const PlayerCar &player, const Track &track, const Models &models )
{
    const int      like = kind == 5 ? 1 : kind == 6 ? 2 : kind;   // without its own: a saloon, a lorry
    const Segment &seg = track.segment( static_cast<long>( ( player.m_s + 60.0 ) / SegmentLength ) );
    int            model = -1;
    for ( size_t i = 0; i < models.m_traffic.size() && model < 0; ++i )
    {
        const VehicleModel &vm = models.m_traffic[i];
        if ( vm.m_animal != PropKindE::COUNT || vm.m_police || vm.m_signature || vm.m_everyday || vm.m_ice >= 0 ) continue;
        const bool fits = like == 0   ? vm.m_twoWheeler
                          : like == 2 ? vm.m_truck && vm.m_fleets == 0
                                      : !vm.m_truck && vm.m_fleets == 0 && vm.m_length > 4.3f && vm.m_length < 4.8f;
        if ( fits ) model = static_cast<int>( i );
    }
    // What the place itself drives (data shapes): its two-wheelers, or its other vehicles.
    std::vector<int> own;
    const BiomeE     id = track.stageBiome( track.stageAt( player.m_s + 60.0 ) );
    const BiomeDef  &place = biomeDef( id );
    if ( place.m_country && ( kind == 0 || kind >= 5 ) )
        for ( const SignaturePick &p : signatureMix( drivePlace( place, id, seg.m_lanes >= 3 ) ) )
        {
            const size_t i = static_cast<size_t>( p.m_signature );
            if ( i >= models.m_signatureModel.size() || models.m_signatureModel[i].empty() ) continue;
            const std::vector<int> &paints = models.m_signatureModel[i];
            const int               m = paints[own.size() % paints.size()];
            const VehicleModel     &vm = models.m_traffic[static_cast<size_t>( m )];
            if ( models.ready( m ) && vm.m_twoWheeler == ( kind == 0 ) ) own.push_back( m );
        }
    const EverydayMix *here = kind == 0 && place.m_country
                                  ? everydayMix( everydayData(), place.m_is )
                                  : nullptr;
    if ( here && here->m_two > 0.0f )
    {
        Rng rng( static_cast<uint64_t>( player.m_s ) );
        for ( int v = 0; v < 3; ++v )
        {
            const int m = models.rideModel( pickTwo( *here, rng ), countryInfo( place.m_country ).m_fleet, v + 1 );
            if ( m >= 0 && models.ready( m ) ) own.push_back( m );
        }
    }
    if ( kind >= 5 && !own.empty() )
    {
        // The lightest of them, or the heaviest.
        auto lighter = [&]( int a, int b )
        {
            return models.m_traffic[static_cast<size_t>( a )].m_mass <
                   models.m_traffic[static_cast<size_t>( b )].m_mass;
        };
        model = kind == 5 ? *std::min_element( own.begin(), own.end(), lighter )
                          : *std::max_element( own.begin(), own.end(), lighter );
    }
    if ( kind == 2 && place.m_country )
    {
        // A lorry of the place.
        Rng rng( static_cast<uint64_t>( player.m_s ) * 131 + static_cast<uint64_t>( id ) );
        if ( const int lorry = lorryPick( models, drivePlace( place, id, seg.m_lanes >= 3 ), rng );
             lorry >= 0 && models.ready( lorry ) )
            model = lorry;
    }
    if ( model < 0 ) return;
    std::erase_if( m_cars, [&]( const TrafficCar &c )
                   { return c.m_s > player.m_s - 20.0 && c.m_s < player.m_s + 250.0; } );
    const int           lane = seg.laneAt( player.m_x );
    static const float  Across[5] = { 0.0f, -0.8f, 0.8f, -0.35f, 0.45f };
    static const float  Ahead[5] = { 0.0f, 2.5f, 3.5f, 6.0f, 8.5f };
    for ( int k = 0; k < ( kind == 0 ? 5 : 1 ); ++k )
    {
        TrafficCar c;
        c.m_model = kind == 0 && !own.empty() ? own[static_cast<size_t>( k ) % own.size()] : model;
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
        c.m_length = vm.m_length;
        c.m_width = vm.m_width;
        c.m_s = player.m_s + 60.0 + static_cast<double>( kind == 0 ? Ahead[k] : 0.0f );
        c.m_x = player.m_x + ( kind == 0 ? Across[k] : 0.0f );
        c.m_lane = lane;
        c.m_xOff = c.m_x - seg.laneX( lane );
        c.m_speed = c.m_cruise = kind == 3 ? 12.0f : 7.0f;
        c.m_swarm = kind == 0;
        c.m_blind = true;
        c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( c.m_s * 64.0 ) + 11u ) );
        c.m_plateAt = id;
        c.m_oncoming = kind == 3;
        c.m_yaw = kind == 3 ? Tau * 0.5f : 0.0f;
        if ( kind == 4 )
        {
            c.m_s = player.m_s + 55.0;
            c.m_plate = 0;   // the blinking in step with the test
            c.m_yaw = 0.35f;
            c.m_speed = 0.0f;
            c.m_state = WreckE::RESTS;
            c.m_rest = 30.0f;
            c.m_damage = 0.4f;
        }
        m_cars.push_back( c );
    }
}

int Traffic::oncomingLanes( const Track &track, const Segment &seg, int &first, int &last ) const
{
    first = 0;
    last = -1;
    const int lanes = seg.m_lanes;
    if ( lanes < 2 || ( seg.m_flags & ( SEG_FORK | SEG_MEDIAN ) ) ) return 0;
    if ( !m_oncoming && !seg.divided() ) return 0;   // behind a barrier it comes in any case
    const bool left = seg.divided() ? seg.m_ownSide < 0
                                    : countryInfo( biomeDef( track.stageBiome( seg.m_stage ) ).m_country ).m_left;
    const int  theirs = lanes / 2;   // of three lanes one
    first = left ? lanes - theirs : 0;
    last = first + theirs - 1;
    return theirs;
}

bool Traffic::twoWay( const Track &track, double from, double to ) const
{
    int side = -1;
    for ( long i = static_cast<long>( from / SegmentLength ); i <= static_cast<long>( to / SegmentLength ); ++i )
    {
        const Segment &seg = track.segment( i );
        int            first = 0, last = -1;
        if ( oncomingLanes( track, seg, first, last ) == 0 ) return false;
        // The border to a country that drives on the other side.
        if ( side >= 0 && side != ( first == 0 ? 0 : 1 ) ) return false;
        side = first == 0 ? 0 : 1;
    }
    for ( double s : { from, 0.5 * ( from + to ), to } )
    {
        const Crossing xc = track.crossingAt( s );
        if ( xc.m_type != CrossingE::NONE && to > xc.m_board - 150.0 && from < xc.m_land + 60.0 ) return false;
    }
    // Not out of the middle of roadworks (before them it waits: Traffic::update).
    for ( double s = to - 260.0; s <= to; s += SegmentLength )
    {
        const Segment &seg = track.segment( static_cast<long>( s / SegmentLength ) );
        if ( seg.m_blockedLanes && !seg.divided() ) return false;
    }
    return true;
}

bool Traffic::laneFree( int lane, double s, const TrafficCar *self ) const
{
    for ( const TrafficCar &c : m_cars )
    {
        if ( &c == self || c.m_lane != lane ) continue;
        if ( c.m_s > s - 18.0 && c.m_s < s + 28.0 ) return false;
    }
    return true;
}

int Traffic::flash( const PlayerCar &player )
{
    int made = 0;
    for ( TrafficCar &c : m_cars )
    {
        const double gap = c.m_s - player.m_s;
        if ( gap < 2.0 || gap > 110.0 || c.m_animal || c.m_swim || c.m_siren || c.m_gone || c.m_yield > 0.0f ) continue;
        if ( c.m_oncoming || c.m_state != WreckE::DRIVES || c.m_convoy ) continue;   // the others answer with their own lights
        if ( std::abs( c.m_x - player.m_x ) > ( c.m_width + player.m_spec.m_width ) * 0.5f + 0.8f ) continue;
        if ( c.m_speed > player.m_speed + 2.0f ) continue;
        if ( c.m_chaos && m_rng.chance( 0.5f ) ) continue;
        c.m_yield = 3.5f;
        ++made;
    }
    return made;
}

int Traffic::honk( const PlayerCar &player, bool &answered, float &pan )
{
    int startled = 0;
    answered = false;
    pan = 0.0f;
    for ( TrafficCar &c : m_cars )
    {
        const double gap = c.m_s - player.m_s;
        if ( c.m_animal && gap > 0.0 && gap < 160.0 && !c.m_swim )
        {
            // No more standing in the road, and off it at a trot.
            c.m_wait = 0.0f;
            c.m_waited = true;
            if ( std::abs( c.m_vx ) < 6.0f ) c.m_vx *= 2.0f;
            ++startled;
        }
        else if ( c.m_chaos && !c.m_animal && !answered && std::abs( gap ) < 60.0 && m_rng.chance( 0.6f ) )
        {
            answered = true;
            pan = clampf( ( c.m_x - player.m_x ) / 6.0f, -1.0f, 1.0f );
        }
    }
    return startled;
}

void Traffic::scanRoadworks( const Track &track, double upTo )
{
    const long last = std::min( static_cast<long>( upTo / SegmentLength ), track.endIndex() - 2 );
    m_scanned = std::max( m_scanned, track.firstIndex() + 1 );
    for ( ; m_scanned <= last; ++m_scanned )
    {
        const Segment &seg = track.segment( m_scanned );
        if ( !( seg.m_flags & SEG_ROADWORKS ) || seg.m_blockedLanes == 0 ) continue;
        const bool   leftClosed = seg.m_blockedLanes & 1u;
        const float  w = seg.laneWidth();
        const float  boundary = leftClosed ? -seg.m_halfWidth + w : seg.m_halfWidth - w;
        const double s = static_cast<double>( m_scanned ) * SegmentLength;
        const bool   zoneStart = !( track.segment( m_scanned - 1 ).m_flags & SEG_ROADWORKS );
        // The shapes of the country (Works.h).
        const BiomeDef   &place = biomeDef( track.stageBiome( track.stageAt( s ) ) );
        const RoadCustoms custom = place.m_country ? roadCustoms( place ) : RoadCustoms();
        const auto        piece = [&]( double at, float x, long nth )
        {
            Obstacle o;
            o.m_s = at;
            o.m_x = x;
            o.m_style = static_cast<uint8_t>( custom.m_worksLine );
            o.m_variant = static_cast<uint8_t>( custom.m_worksLine == WorksLineE::BAKE
                                                    ? ( leftClosed ? 1 : 0 )
                                                    : nth % worksVariants( custom.m_worksLine ) );
            m_obstacles.push_back( o );
        };
        if ( zoneStart )
        {
            // A taper of cones from the road's edge to the lane line, the arrow board in the closed lane.
            const float edge = leftClosed ? -seg.m_halfWidth + 0.4f : seg.m_halfWidth - 0.4f;
            for ( int k = 0; k < 5; ++k )
                piece( s - 24.0 + 6.0 * k, lerpf( edge, boundary, static_cast<float>( k ) / 4.0f ), k );
            Obstacle board;
            board.m_s = s - 30.0;
            board.m_x = leftClosed ? -seg.m_halfWidth + w * 0.5f : seg.m_halfWidth - w * 0.5f;
            board.m_kind = leftClosed ? 2 : 1;
            board.m_style = static_cast<uint8_t>( custom.m_worksSign );
            m_obstacles.push_back( board );
            // The flagman stands on the verge beside their barrier, facing what comes.
            if ( custom.m_worksSign == WorksSignE::FLAGMAN )
                addWorker( track, s - 31.0, ( leftClosed ? -1.0f : 1.0f ) * ( seg.m_halfWidth + 0.7f ), PI, true );
            // Every second road work has a machine and workers, a little way in.
            m_siteAt = hash64( m_worksSeed ^ static_cast<uint64_t>( m_scanned ) ) & 1u ? m_scanned + 8 : -1;
        }
        if ( m_scanned == m_siteAt ) addWorksite( track, m_scanned );
        if ( m_scanned % 2 == 0 ) piece( s, boundary, m_scanned / 2 );
    }
}

void Traffic::addWorker( const Track &track, double s, float x, float yaw, bool flag )
{
    const BiomeDef &place = biomeDef( track.stageBiome( track.stageAt( s ) ) );
    LookContext     ctx;
    ctx.m_country = place.m_country;
    ctx.m_region = place.m_region;
    ctx.m_place = place.m_is.m_key;
    ctx.m_fleet = countryInfo( place.m_country ).m_fleet;
    ctx.m_rural = true;
    ctx.m_kind = KindE::WORKER;
    const uint64_t key = hash64( m_worksSeed ^ static_cast<uint64_t>( s * 4.0 ) );
    m_workers.push_back( { s, x, yaw, flag, pickLook( ctx, key ) } );
}

void Traffic::addWorksite( const Track &track, long index )
{
    const Segment &seg = track.segment( index );
    const double   s = static_cast<double>( index ) * SegmentLength;
    const float    closed = seg.m_blockedLanes & 1u ? -1.0f : 1.0f;   // the closed side
    Worksite       site;
    site.m_s = s;
    // In the outer part of the closed lane, clear of the lane line.
    site.m_x = closed * ( seg.m_halfWidth - seg.laneWidth() * 0.5f + 0.15f );
    site.m_open = -closed;
    site.m_machine =
        static_cast<WorksMachineE>( ( hash64( m_worksSeed + static_cast<uint64_t>( index ) ) >> 8 ) % WorksMachines );
    m_sites.push_back( site );
    // One behind the machine in the closed lane, one on the verge looking across.
    addWorker( track, s + 3.2, site.m_x, PI, false );
    addWorker( track, s - 1.0, closed * ( seg.m_halfWidth + 0.6f ), closed < 0.0f ? PI * 0.5f : -PI * 0.5f, false );
}

void Traffic::update( float dt, const Track &track, PlayerCar &player, const Models &models, TrafficEvents &ev,
                      PlayerCar *second, TrafficEvents *secondEv )
{
    // With two players vehicles come and go by the one in front and the one behind, and behave towards the nearer.
    // With one, all of them are that one.
    PlayerCar &carLead = second && second->m_s > player.m_s ? *second : player;
    PlayerCar &carTrail = second && &carLead == &player ? *second : player;
    // Spawn ahead, beyond the fog.
    const BiomeMix mix = track.biomeMix( carLead.m_s + 900.0 );
    const float    density = lerpf( biomeDef( mix.m_from ).m_traffic, biomeDef( mix.m_to ).m_traffic, mix.m_t ) *
                             std::min( 1.8f, 0.85f + 0.12f * static_cast<float>( carLead.m_s / 5000.0 ) ) *
                             tuning().m_traffic * m_density;
    if ( m_spawnS < carLead.m_s + 220.0 ) m_spawnS = carLead.m_s + 220.0;
    // The country decides the side: slower cars keep right, or left where they drive on the left.
    const int          playerStage = track.stageAt( carLead.m_s );
    const bool         keepLeft = countryInfo( biomeDef( track.stageBiome( playerStage ) ).m_country ).m_left;
    const BiomeE       spawnId = track.stageBiome( track.stageAt( carLead.m_s + 900.0 ) );
    const BiomeDef    &spawnPlace = biomeDef( spawnId );
    const CountryInfo &spawnLand = countryInfo( spawnPlace.m_country );
    const uint32_t     fleetBit = 1u << static_cast<unsigned>( spawnLand.m_fleet );
    const uint8_t      styles = spawnPlace.m_country ? roadCustoms( spawnPlace ).m_styles : 0;
    m_clock += dt;

    // Animals of the place cross the road now and then, out in the country.
    if ( m_animalS < carLead.m_s + 500.0 ) m_animalS = carLead.m_s + 500.0 + m_rng.range( 300.0f, 1200.0f );
    if ( m_density > 0.0f && carLead.m_s + 800.0 > m_animalS && !spawnPlace.m_piste )
    {
        std::vector<int> fauna;
        if ( spawnPlace.m_lanes <= 2 && spawnPlace.m_country )
        {
            for ( const PropRule &r : spawnPlace.m_props )
                for ( size_t i = 0; i < models.m_traffic.size(); ++i )
                    if ( r.m_kind != PropKindE::LANDMARK && models.m_traffic[i].m_animal == r.m_kind )
                        fauna.push_back( static_cast<int>( i ) );
            // A park's roaming animals cross as well.
            for ( const RoamRule &r : spawnPlace.m_roam )
                if ( const auto found = models.m_roamModel.find( r.m_species ); found != models.m_roamModel.end() )
                    fauna.push_back( found->second );
        }
        const Segment &seg = track.segment( static_cast<long>( m_animalS / SegmentLength ) );
        if ( !fauna.empty() && !spawnPlace.m_ice && !spawnPlace.m_tide && !( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE ) ) && m_animalS > StartLine + 300.0 &&
             !motorwayAlong( track, m_animalS - 100.0, m_animalS + 50.0 ) )
        {
            const int model = fauna[static_cast<size_t>( m_rng.rangeInt( 0, static_cast<int>( fauna.size() ) - 1 ) )];
            const VehicleModel &vm = models.m_traffic[static_cast<size_t>( model )];
            const PropKindE     kind = vm.m_animal;
            const bool  herd = kind == PropKindE::SHEEP || kind == PropKindE::COW || kind == PropKindE::ZEBRA ||
                               kind == PropKindE::CAMEL || kind == PropKindE::BISON || kind == PropKindE::REINDEER ||
                               kind == PropKindE::YAK || kind == PropKindE::LLAMA || kind == PropKindE::LANDMARK;
            const float pace = kind == PropKindE::LANDMARK                               ? vm.m_pace
                               : kind == PropKindE::KANGAROO                             ? 7.0f
                               : kind == PropKindE::ZEBRA                                ? 3.0f
                               : kind == PropKindE::HORSE                                ? 2.5f
                               : kind == PropKindE::MOOSE || kind == PropKindE::REINDEER ? 2.0f
                               : kind == PropKindE::SHEEP                                ? 1.5f
                                                                                         : 1.1f;
            const float side = m_rng.chance( 0.5f ) ? 1.0f : -1.0f;
            const int   count = herd ? m_rng.rangeInt( 1, 3 ) : 1;
            for ( int k = 0; k < count; ++k )
            {
                TrafficCar a;
                a.m_animal = true;
                a.m_model = model;
                a.m_s = m_animalS + static_cast<double>( k ) * m_rng.range( 3.0f, 6.0f );
                a.m_x = side * ( seg.m_halfWidth + 4.0f + 2.5f * static_cast<float>( k ) );
                a.m_vx = -side * pace * m_rng.range( 0.85f, 1.15f );
                a.m_yaw = a.m_vx > 0.0f ? Tau * 0.25f : -Tau * 0.25f;
                a.m_length = vm.m_width;
                a.m_width = vm.m_length;
                a.m_lane = -1;
                a.m_passed = true;
                m_cars.push_back( a );
            }
            ev.m_animal = static_cast<int>( kind );
        }
        m_animalS += m_rng.range( 900.0f, 2400.0f );
    }
    // Under the sea: shoals, sharks, rays, whales and crabs round the glass tunnel.
    {
        const BiomeDef &sea = biomeDef( track.stageBiome( track.stageAt( carLead.m_s + 500.0 ) ) );
        if ( m_swimS < carLead.m_s + 200.0 ) m_swimS = carLead.m_s + 200.0 + m_rng.range( 0.0f, 80.0f );
        if ( !sea.m_swim.empty() && sea.m_crossing == CrossingE::NONE && carLead.m_s + 460.0 > m_swimS )
        {
            float total = 0.0f;
            for ( const SwimRule &r : sea.m_swim ) total += r.m_weight;
            float           pick = m_rng.range( 0.0f, total );
            const SwimRule *rule = &sea.m_swim.front();
            for ( const SwimRule &r : sea.m_swim )
            {
                if ( pick < r.m_weight )
                {
                    rule = &r;
                    break;
                }
                pick -= r.m_weight;
            }
            const int model = rule->m_shape >= 0 && rule->m_shape < static_cast<int>( models.m_creatureModel.size() )
                                  ? models.m_creatureModel[static_cast<size_t>( rule->m_shape )]
                                  : -1;
            if ( model >= 0 && rule->m_circle )
            {
                // Sharks round the tube: circling over it a little ahead, the car passing under them.
                const int      count = m_rng.rangeInt( rule->m_countMin, std::max( 2, rule->m_countMax ) );
                const Segment &seaSeg = track.segment( static_cast<long>( m_swimS / SegmentLength ) );
                const float    top = ( seaSeg.m_halfWidth + RumbleWidth + 2.6f ) * 0.82f + 0.2f;
                const float    radius = m_rng.range( 12.0f, 18.0f ),
                               speed = m_rng.range( 4.0f, 6.5f ) * ( m_rng.chance( 0.5f ) ? 1.0f : -1.0f );
                const float    lift = std::max( top + 2.5f, m_rng.range( rule->m_liftMin, rule->m_liftMax ) );
                for ( int k = 0; k < count; ++k )
                {
                    TrafficCar a;
                    a.m_swim = true;
                    a.m_animal = true;
                    a.m_passed = true;
                    a.m_lane = -1;
                    a.m_model = model;
                    a.m_orbit = radius + m_rng.range( -2.0f, 2.0f );
                    a.m_orbitS = m_swimS + 40.0;
                    a.m_orbitA =
                        Tau * static_cast<float>( k ) / static_cast<float>( count ) + m_rng.range( -0.3f, 0.3f );
                    a.m_orbitW = speed / a.m_orbit;
                    a.m_s = a.m_orbitS + static_cast<double>( a.m_orbit * std::cos( a.m_orbitA ) );
                    a.m_x = a.m_orbit * std::sin( a.m_orbitA );
                    a.m_lift = lift + m_rng.range( -1.0f, 1.5f );
                    a.m_length = models.m_traffic[static_cast<size_t>( model )].m_length;
                    a.m_width = models.m_traffic[static_cast<size_t>( model )].m_width;
                    m_cars.push_back( a );
                }
            }
            else if ( model >= 0 )
            {
                // A group beside the tunnel, close to the glass, or over it, along the road or across it.
                const int   count = m_rng.rangeInt( rule->m_countMin, rule->m_countMax );
                const float side = m_rng.chance( 0.5f ) ? 1.0f : -1.0f;
                const float lift = m_rng.range( rule->m_liftMin, rule->m_liftMax );
                const bool  across = lift > 9.0f && m_rng.chance( 0.5f );
                const float along = m_rng.range( -6.0f, 14.0f ), vx = across ? -side * m_rng.range( 1.5f, 4.0f ) : 0.0f;
                const Segment &seaSeg = track.segment( static_cast<long>( m_swimS / SegmentLength ) );
                const float    clear = seaSeg.m_halfWidth + RumbleWidth + 2.6f + 1.5f +
                                       0.5f * models.m_traffic[static_cast<size_t>( model )].m_width;
                const float    x0 =
                    across ? side * m_rng.range( 30.0f, 50.0f ) : side * m_rng.range( clear, clear + 14.0f );
                for ( int k = 0; k < count; ++k )
                {
                    TrafficCar a;
                    a.m_swim = true;
                    a.m_animal = true;
                    a.m_passed = true;
                    a.m_lane = -1;
                    a.m_model = model;
                    a.m_s = m_swimS + static_cast<double>( m_rng.range( -8.0f, 8.0f ) );
                    a.m_x = x0 + m_rng.range( -4.0f, 4.0f );
                    if ( !across ) a.m_x = side * std::max( clear, std::abs( a.m_x ) );
                    a.m_lift = std::max( 0.0f, lift + ( count > 1 ? m_rng.range( -2.0f, 2.0f ) : 0.0f ) );
                    a.m_speed = along;
                    a.m_cruise = along;
                    a.m_vx = vx;
                    a.m_yaw = std::atan2( vx, std::abs( along ) > 0.5f ? along : 0.5f ) +
                              ( along < -0.5f ? Tau * 0.5f : 0.0f );
                    a.m_length = models.m_traffic[static_cast<size_t>( model )].m_length;
                    a.m_width = models.m_traffic[static_cast<size_t>( model )].m_width;
                    m_cars.push_back( a );
                }
            }
            m_swimS += m_rng.range( 10.0f, 36.0f );
        }
    }
    // Everyday cars and lorries, and now and then what the region drives: tuk-tuks, yellow cabs, road trains.
    // The everyday two-wheelers (data/traffic.txt, "two"): one of the place's kinds, its riders its people.
    const EverydayMix *here = spawnPlace.m_country
                                  ? everydayMix( everydayData(), spawnPlace.m_is )
                                  : nullptr;
    // The menu's drive takes what is built; a race has waited for all of the place, and what comes must not depend on it.
    auto there = [&]( int model ) { return model >= 0 && ( !m_onlyReady || models.ready( model ) ); };
    auto twoWheeler = [&]( Rng &rng ) -> int
    {
        const TwoE kind = pickTwo( *here, rng );
        const int  model = models.rideModel( kind, spawnLand.m_fleet, rng.rangeInt( 0, RideVariants - 1 ) );
        return there( model ) ? model : -1;
    };
    auto vehicle = [&]( Rng &rng, bool city, int &swarm, bool flocks, bool motorway ) -> int
    {
        const bool park = spawnPlace.m_park != ParkE::NONE;
        // Over the ice only its own machines: snowmobiles mostly, now and then something bigger, the balloon tyres near
        // the big station on Ross Island.
        if ( spawnPlace.m_piste )
        {
            const bool       ross = static_cast<int>( spawnId ) == biomeId( "ROSS_ISLAND" );
            const float      share[5] = { 0.56f, 0.2f, 0.14f, 0.1f, ross ? 0.35f : 0.0f };
            float            sum = 0.0f;
            std::vector<int> of[5];
            for ( size_t i = 0; i < models.m_traffic.size(); ++i )
                if ( const int ice = models.m_traffic[i].m_ice; ice >= 0 ) of[ice].push_back( static_cast<int>( i ) );
            for ( float s : share ) sum += s;
            float at = rng.range( 0.0f, sum );
            int   kind = 0;
            while ( kind < 4 && at > share[kind] ) at -= share[kind++];
            return of[kind][static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( of[kind].size() ) - 1 ) )];
        }
        // A motorway takes only what can keep up, and no town's vehicles.
        city = city && !motorway;
        auto goes = [&]( int m )
        { return there( m ) && ( !motorway || fitsMotorway( models.m_traffic[static_cast<size_t>( m )] ) ); };
        if ( here && !park && !motorway )
        {
            const int riders = twoSpawn( *here, drivePlace( spawnPlace, spawnId, city ).m_town, m_wintry,
                                         flocks && ( styles & StyleScooters ), rng );
            const int two = riders ? twoWheeler( rng ) : -1;
            if ( two >= 0 )
            {
                swarm = riders > 1 ? riders : 0;
                return two;
            }
        }
        std::vector<int> cars, trucks, local;
        int              roadTrain = -1;
        for ( size_t i = 0; i < models.m_traffic.size(); ++i )
        {
            const VehicleModel &vm = models.m_traffic[i];
            if ( vm.m_animal != PropKindE::COUNT || vm.m_police || vm.m_signature || vm.m_everyday || vm.m_ridden ||
                 vm.m_harvest || vm.m_tractor >= 0 || vm.m_ice >= 0 || ( motorway && !fitsMotorway( vm ) ) )
                continue;
            if ( vm.m_fleets == 0 )
                ( vm.m_truck ? trucks : cars ).push_back( static_cast<int>( i ) );
            else if ( !park && ( vm.m_fleets & fleetBit ) && spawnPlace.m_country &&
                      ( vm.m_where == 0 || ( vm.m_where == 1 ) == city ) )
            {
                local.push_back( static_cast<int>( i ) );
                if ( vm.m_truck &&
                     ( roadTrain < 0 || vm.m_length > models.m_traffic[static_cast<size_t>( roadTrain )].m_length ) )
                    roadTrain = static_cast<int>( i );
            }
        }
        auto pick = [&]( const std::vector<int> &from )
        { return from[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( from.size() ) - 1 ) )]; };
        // What the region's streets look like (data/traffic.txt): its lorries, its own models, its everyday cars.
        const EverydayData &everyday = everydayData();
        const EverydayMix  *mix = spawnPlace.m_country && !models.m_everydayModel.empty()
                                      ? everydayMix( everyday, spawnPlace.m_is )
                                      : nullptr;
        // (Few lorries on a park's roads, many on a motorway.)
        const float lorries = ( mix ? mix->m_trucks * 0.01f : 0.14f ) * ( park ? 0.2f : motorway ? 1.8f : 1.0f );
        const bool  truck = rng.chance( motorway ? std::min( lorries, 0.45f ) : lorries );
        int        model = !local.empty() && rng.chance( mix ? mix->m_local * 0.01f : 0.38f ) ? pick( local )
                           : truck                                                          ? pick( trucks )
                                                                                             : pick( cars );
        if ( mix && !truck && ( local.empty() || std::find( local.begin(), local.end(), model ) == local.end() ) )
        {
            const auto [body, paint] = pickEveryday( *mix, rng );
            const int own = models.m_everydayModel[static_cast<size_t>( body )][static_cast<size_t>( paint )];
            if ( goes( own ) ) model = own;
        }
        // A lorry of the place's own (data shapes with "lorry") in the place of the one that is the same everywhere.
        if ( truck && spawnPlace.m_country && !models.m_signatureModel.empty() )
            if ( const int own = lorryPick( models, drivePlace( spawnPlace, spawnId, city ), rng );
                 goes( own ) )
                model = own;
        // The country's way of driving: tractors on its country roads, road trains in the outback.
        // Which tractor: the one answer the fields ask too (Tractors.h).
        if ( spawnPlace.m_country && !city && !park && !motorway &&
             rng.chance( ( styles & StyleTractors ) ? 0.14f : 0.04f ) )
        {
            const bool        old = rng.chance( 0.35f ), loaded = m_harvest && rng.chance( 0.4f );
            const TractorPick want = tractorFor( spawnPlace.m_is, old, static_cast<uint64_t>( rng.rangeInt( 0, 1 << 20 ) ) );
            for ( size_t i = 0; i < models.m_traffic.size(); ++i )
            {
                const VehicleModel &vm = models.m_traffic[i];
                if ( vm.m_tractor != static_cast<int8_t>( want.m_form ) ||
                     ColorToInt( vm.m_paint ) != ColorToInt( want.m_paint ) )
                    continue;
                if ( vm.m_harvest == loaded || !vm.m_harvest ) model = static_cast<int>( i );
                if ( vm.m_harvest == loaded ) break;
            }
        }
        if ( ( styles & StyleRoadTrains ) && !city && !park && roadTrain >= 0 && rng.chance( 0.2f ) ) model = roadTrain;
        // The vehicles the country is known for (the data shapes that drive) take their share.
        if ( spawnPlace.m_country && !models.m_signatureModel.empty() )
        {
            const int own = signaturePick( models, drivePlace( spawnPlace, spawnId, city ), rng, m_ownOnly );
            if ( goes( own ) ) model = own;
        }
        return model;
    };
    while ( m_density > 0.0f && m_spawnS < carLead.m_s + 1050.0 )
    {
        m_spawnS += static_cast<double>( lerpf( 200.0f, 60.0f, std::min( 1.0f, density / 1.8f ) ) *
                                         m_rng.range( 0.55f, 1.45f ) * m_spawnThin * ( spawnPlace.m_piste ? 3.0f : 1.0f ) );
        const Segment &seg = track.segment( static_cast<long>( m_spawnS / SegmentLength ) );
        if ( m_spawnS < StartLine + 150.0 ) continue;
        const Crossing xc = track.crossingAt( m_spawnS );
        if ( xc.m_type != CrossingE::NONE && m_spawnS > xc.m_board - 150.0 && m_spawnS < xc.m_land + 60.0 ) continue;
        if ( m_gate.m_on && std::abs( m_spawnS - m_gate.m_s ) < 40.0 ) continue;
        TrafficCar c;
        c.m_s = m_spawnS;
        // Its own half of a road of two directions (and there fewer of them: they share half the lanes).
        int       oncFirst = 0, oncLast = -1;
        const int own = seg.m_lanes - oncomingLanes( track, seg, oncFirst, oncLast );
        const int ownFirst = oncFirst == 0 ? oncLast + 1 : 0;
        // Light: as many as before in each lane; denser: the player's own half fuller, and more to overtake.
        const float share = seg.divided() ? 1.0f : static_cast<float>( seg.m_lanes ) / static_cast<float>( own );
        m_spawnThin = 1.0f + ( share - 1.0f ) * ( m_oncoming >= 3 ? 0.3f : m_oncoming == 2 ? 0.6f : 1.0f );
        int lane = ownFirst + m_rng.rangeInt( 0, own - 1 );
        for ( int tries = 0; tries < own && laneClosedAhead( track, c.m_s - 40.0, lane, 80.0 ); ++tries )
            lane = ownFirst + ( lane - ownFirst + 1 ) % own;
        if ( laneClosedAhead( track, c.m_s - 40.0, lane, 80.0 ) || !laneFree( lane, c.m_s, nullptr ) ) continue;
        c.m_lane = lane;
        c.m_x = seg.laneX( lane );
        c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( c.m_s * 64.0 ) ) );
        c.m_plateAt = spawnId;
        int        swarm = 0;
        const bool motorway = motorwayAlong( track, c.m_s - 200.0, c.m_s + 400.0 );
        c.m_model = vehicle( m_rng, seg.m_lanes >= 3, swarm, true, motorway );
        if ( swarm == 0 && !motorway )
            if ( const int timed = timedPick( models, track, spawnPlace, spawnId, seg.m_lanes >= 3, c.m_s ); there( timed ) )
                c.m_model = timed;
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
        c.m_length = vm.m_length;
        c.m_width = vm.m_width;
        // On a motorway the lorries keep to the outer lanes (never the one at the barrier).
        if ( motorway && vm.m_truck && own > 1 )
        {
            const int outer = keepLeft ? ownFirst : ownFirst + own - 1;
            const int inner = keepLeft ? ownFirst + own - 1 : ownFirst;
            if ( !laneClosedAhead( track, c.m_s - 40.0, outer, 80.0 ) && laneFree( outer, c.m_s, nullptr ) )
                lane = outer;
            else if ( lane == inner )
                continue;
            c.m_lane = lane;
            c.m_x = seg.laneX( lane );
        }
        const float laneBonus = static_cast<float>( keepLeft ? lane : seg.m_lanes - 1 - lane ) * 2.0f;
        if ( motorway )
            c.m_cruise = vm.m_truck ? m_rng.range( 20.0f, 24.0f )
                                    : std::min( 36.0f, m_rng.range( 24.0f, 32.0f ) + laneBonus );
        else
            c.m_cruise =
                ( vm.m_truck ? m_rng.range( 15.0f, 20.0f ) : m_rng.range( 16.0f, 26.0f ) + laneBonus ) * vm.m_pace;
        c.m_speed = c.m_cruise;
        c.m_chaos = ( styles & StyleChaos ) != 0;
        c.m_weave = m_rng.range( 0.0f, Tau );
        const float laneHalf = seg.laneWidth() * 0.5f - vm.m_width * 0.5f - 0.1f;
        if ( vm.m_group && swarm == 0 )
        {   // Touring friends ride a few together, and take the room of as many single ones.
            swarm = m_rng.rangeInt( 2, 3 );
            m_spawnS += static_cast<double>( lerpf( 200.0f, 60.0f, std::min( 1.0f, density / 1.8f ) ) *
                                             static_cast<float>( swarm - 1 ) * m_spawnThin );
        }
        for ( int k = 0; k < std::max( 1, swarm ); ++k )
        {
            TrafficCar b = c;
            b.m_swarm = swarm > 0;
            if ( b.m_swarm )
            {
                // Side by side and one behind the other, all at much the same pace.
                b.m_s = c.m_s + static_cast<double>( k ) * static_cast<double>( m_rng.range( 2.0f, 4.0f ) );
                b.m_xOff = m_rng.range( -1.0f, 1.0f ) * std::max( 0.0f, laneHalf );
                b.m_x += b.m_xOff;
                b.m_cruise = c.m_cruise * m_rng.range( 0.96f, 1.04f );
                b.m_speed = b.m_cruise;
                b.m_weave = m_rng.range( 0.0f, Tau );
                // A swarm of everyday riders is no row of twins: each their own machine.
                const int other = k > 0 && vm.m_ridden && here ? twoWheeler( m_rng ) : -1;
                if ( other >= 0 )
                {
                    const VehicleModel &om = models.m_traffic[static_cast<size_t>( other )];
                    b.m_model = other;
                    b.m_length = om.m_length;
                    b.m_width = om.m_width;
                }
            }
            m_cars.push_back( b );
        }
        if ( swarm > 0 ) m_spawnS += 4.0 * swarm;   // the swarm takes its room
        if ( vm.m_ice == 3 ) m_spawnS += 150.0;    // a long gap behind a tractor train
    }
    // Where much of the traffic rides (Vietnam, Indonesia, India, Benin), riders keep to the kerb besides, slower than the
    // cars: the street is full of them, and the other lanes stay as free as before.
    m_kerbS = std::max( m_kerbS, carLead.m_s + 220.0 );
    while ( m_density > 0.0f && m_kerbS < carLead.m_s + 1040.0 && !spawnPlace.m_piste )
    {
        if ( !here || m_wintry || here->m_two <= KerbRidersFrom || spawnPlace.m_park != ParkE::NONE )
        {
            m_kerbS = carLead.m_s + 1040.0;
            break;
        }
        m_kerbS += static_cast<double>( KerbRidersApart / ( here->m_two - KerbRidersFrom ) * m_rng.range( 0.2f, 1.8f ) );
        const Segment &seg = track.segment( static_cast<long>( m_kerbS / SegmentLength ) );
        const Crossing xc = track.crossingAt( m_kerbS );
        const int      kerb = keepLeft ? 0 : seg.m_lanes - 1;
        if ( seg.m_lanes < 3 || m_kerbS < StartLine + 60.0 || laneClosedAhead( track, m_kerbS - 40.0, kerb, 80.0 ) ) continue;
        if ( motorwayAlong( track, m_kerbS - 200.0, m_kerbS + 400.0 ) ) continue;
        if ( xc.m_type != CrossingE::NONE && m_kerbS > xc.m_board - 150.0 && m_kerbS < xc.m_land + 60.0 ) continue;
        // They may come close to each other, not to a car or a lorry in their lane.
        if ( std::any_of( m_cars.begin(), m_cars.end(), [&]( const TrafficCar &o )
                          { return o.m_lane == kerb && std::abs( o.m_s - m_kerbS ) < ( o.m_swarm ? 3.0 : 14.0 ); } ) )
            continue;
        TrafficCar c;
        c.m_model = twoWheeler( m_rng );
        if ( c.m_model < 0 ) continue;
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
        const float         half = seg.laneWidth() * 0.5f,
                            room = std::max( 0.0f, half - vm.m_width * 0.5f - 0.15f );
        c.m_s = m_kerbS;
        c.m_length = vm.m_length;
        c.m_width = vm.m_width;
        c.m_lane = kerb;
        c.m_swarm = true;
        c.m_kerb = true;
        c.m_xOff = ( keepLeft ? -1.0f : 1.0f ) * room * m_rng.range( 0.5f, 1.0f );
        c.m_x = seg.laneX( kerb ) + c.m_xOff;
        c.m_cruise = m_rng.range( 11.0f, 17.0f );
        c.m_speed = c.m_cruise;
        c.m_weave = m_rng.range( 0.0f, Tau );
        c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( c.m_s * 64.0 ) ) );
        c.m_plateAt = spawnId;
        m_cars.push_back( c );
    }
    // What comes the other way on a road of two directions: a stream of its own, which comes along whether the player
    // drives or stands. Only where its whole way to the player and past is such a road.
    if ( m_density > 0.0f )
    {
        m_oncomingDue -= static_cast<double>( ( std::max( 0.0f, carLead.m_speed ) + 22.0f ) * dt );
        const double at = carLead.m_s + m_oncomingAhead;
        if ( m_oncomingDue <= 0.0 )
        {
            const bool test = m_oncomingAhead < 1000.0;
            m_oncomingAhead = 1050.0;
            m_oncomingDue = 150.0;   // not here: ask again soon
            const Segment &seg = track.segment( static_cast<long>( at / SegmentLength ) );
            int            first = 0, last = -1;
            // (The tide over a causeway keeps them at home, a few at first, then all.)
            if ( twoWay( track, carTrail.m_s - 150.0, at + 80.0 ) && oncomingLanes( track, seg, first, last ) > 0 &&
                 ( m_oncomingShare >= 1.0f || m_rngOncoming.chance( m_oncomingShare ) ) )
            {
                // (On a carriageway of its own it is only seen, and there are more lanes of it.)
                const float spacing = seg.divided()     ? 0.8f / static_cast<float>( last - first + 1 )
                                      : m_oncoming >= 3 ? 0.45f
                                      : m_oncoming == 2 ? 0.75f
                                                        : 1.3f;
                m_oncomingDue = static_cast<double>( lerpf( 1000.0f, 380.0f, std::min( 1.0f, density / 1.8f ) ) *
                                                     m_rngOncoming.range( 0.4f, 1.6f ) * spacing * ( spawnPlace.m_piste ? 2.2f : 1.0f ) );
                // One, or a few behind each other.
                const int lane = m_rngOncoming.rangeInt( first, last );
                const int count = test ? 3 : spawnPlace.m_piste ? 1 : m_rngOncoming.chance( 0.3f ) ? m_rngOncoming.rangeInt( 2, 3 ) : 1;
                double     s = at;
                const bool free = laneFree( lane, at + 20.0, nullptr );
                const bool motorway = motorwayAlong( track, carTrail.m_s - 150.0, at + 80.0 );
                const int  outer = first == 0 ? first : last;   // their carriageway's outer lane
                for ( int k = 0; k < count && free; ++k )
                {
                    TrafficCar c;
                    int        swarm = 0;
                    c.m_oncoming = true;
                    c.m_model = vehicle( m_rngOncoming, seg.m_lanes >= 3, swarm, false, motorway );
                    if ( !motorway )
                        if ( const int timed = timedPick( models, track, spawnPlace, spawnId, seg.m_lanes >= 3, s ); there( timed ) )
                            c.m_model = timed;
                    const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
                    c.m_s = s;
                    s += static_cast<double>( vm.m_length + m_rngOncoming.range( 12.0f, 30.0f ) );
                    c.m_lane = motorway && vm.m_truck ? outer : lane;
                    if ( c.m_lane != lane && !laneFree( c.m_lane, c.m_s + 20.0, nullptr ) ) continue;
                    c.m_x = seg.laneX( c.m_lane );
                    c.m_length = vm.m_length;
                    c.m_width = vm.m_width;
                    if ( motorway )
                        c.m_cruise = vm.m_truck ? m_rngOncoming.range( 20.0f, 24.0f )
                                                : m_rngOncoming.range( 24.0f, 36.0f );
                    else
                        c.m_cruise =
                            ( vm.m_truck ? m_rngOncoming.range( 15.0f, 20.0f )
                                         : m_rngOncoming.range( 16.0f, 26.0f ) ) *
                            vm.m_pace;
                    c.m_speed = c.m_cruise;
                    c.m_yaw = Tau * 0.5f;
                    c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( ( c.m_s + 4096.0 ) * 64.0 ) ^
                                                               ( static_cast<uint64_t>( lane ) << 40 ) ) );
                    c.m_plateAt = spawnId;
                    // Dense traffic: now and then the last of a few is in a hurry and overtakes the others, out in
                    // the player's half while the way is clear there (below).
                    if ( m_oncoming >= 3 && !seg.divided() && k == count - 1 && k > 0 && ( test || m_rngOncoming.chance( 0.45f ) ) )
                    {
                        c.m_overtake = 1;
                        c.m_cruise = std::max( c.m_cruise, m_cars.back().m_cruise + 9.0f );
                        c.m_speed = m_cars.back().m_speed;
                    }
                    m_cars.push_back( c );
                }
            }
        }
    }
    if ( !m_gate.m_on ) packSpawn( dt, track, carLead, models );
    // For the pictures (SUNSTREAK_ICE_SHOW): one of each machine of the ice beside the track, keeping pace.
    if ( static const bool show = std::getenv( "SUNSTREAK_ICE_SHOW" ) != nullptr; show && spawnPlace.m_piste )
    {
        m_cars.clear();
        int        had = 0;
        const Segment &seg = track.segment( static_cast<long>( ( carLead.m_s + 30.0 ) / SegmentLength ) );
        const float     away[5] = { 14.0f, 17.0f, 24.0f, 44.0f, 30.0f };
        for ( size_t i = 0; i < models.m_traffic.size(); ++i )
        {
            const int ice = models.m_traffic[i].m_ice;
            if ( ice < 0 || ( had & ( 1 << ice ) ) ) continue;
            had |= 1 << ice;
            TrafficCar c;
            c.m_model = static_cast<int>( i );
            c.m_length = models.m_traffic[i].m_length;
            c.m_width = models.m_traffic[i].m_width;
            c.m_s = carLead.m_s + static_cast<double>( away[ice] );
            c.m_x = ( ice % 2 ? 1.0f : -1.0f ) * ( seg.m_halfWidth + ( ice == 3 ? 8.0f : 1.6f ) );
            c.m_lane = -1;
            c.m_speed = c.m_cruise = carLead.m_speed;
            m_cars.push_back( c );
        }
    }
    scanRoadworks( track, carLead.m_s + 900.0 );

    // Now and then an ambulance or a fire engine on a run: from behind when the player is slower than it, else ahead.
    if ( m_density > 0.0f && carLead.m_s > m_sirenS && !spawnPlace.m_piste )
    {
        m_sirenS = carLead.m_s + static_cast<double>( m_rng.range( 3500.0f, 8000.0f ) );
        const bool fire = m_rng.chance( 0.4f );
        float      cruise = fire ? 30.0f : 36.0f;
        const bool behind = carLead.m_speed < cruise - 3.0f;
        TrafficCar c;
        c.m_s = behind ? carTrail.m_s - 120.0 : carLead.m_s + m_sirenAhead;
        m_sirenAhead = 900.0;
        const Segment  &seg = track.segment( static_cast<long>( c.m_s / SegmentLength ) );
        const Crossing  xc = track.crossingAt( c.m_s );
        const BiomeDef &place = biomeDef( track.stageBiome( track.stageAt( c.m_s ) ) );
        const int       model = serviceModel( models, place, fire ? "FIRE_ENGINE" : "AMBULANCE" );
        const bool      busy =
            std::any_of( m_cars.begin(), m_cars.end(), []( const TrafficCar &o ) { return o.m_siren != 0; } );
        const bool aboard = xc.m_type != CrossingE::NONE && c.m_s > xc.m_board - 150.0 && c.m_s < xc.m_land + 60.0;
        if ( model >= 0 && !busy && !aboard && c.m_s > StartLine + 150.0 && !( seg.m_flags & SEG_FORK ) )
        {
            if ( behind ) cruise = std::max( cruise, carLead.m_speed + 6.0f );
            const VehicleModel &vm = models.m_traffic[static_cast<size_t>( model )];
            c.m_model = model;
            c.m_length = vm.m_length;
            c.m_width = vm.m_width;
            c.m_siren = static_cast<uint8_t>(
                place.m_country && countryInfo( place.m_country ).m_fleet == FleetE::EUROPE ? 2 : 1 );
            // The fast lane (of its half, on a road of two directions).
            int first = 0, last = -1;
            oncomingLanes( track, seg, first, last );
            c.m_lane = last < first ? ( keepLeft ? seg.m_lanes - 1 : 0 ) : first == 0 ? last + 1 : first - 1;
            c.m_x = seg.laneX( c.m_lane );
            c.m_cruise = cruise;
            c.m_speed = cruise;
            c.m_passed = behind;
            c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( c.m_s * 64.0 ) + 7u ) );
            c.m_plateAt = track.stageBiome( track.stageAt( c.m_s ) );
            m_cars.push_back( c );
        }
    }
    // Ahead of a siren the traffic pulls over.
    std::vector<const TrafficCar *> sirens;
    bool                            meeting = false;   // something comes the other way, about to pass the player
    for ( const TrafficCar &c : m_cars )
    {
        if ( c.m_siren ) sirens.push_back( &c );
        const double ahead = c.m_s - carLead.m_s;
        meeting = meeting || ( c.m_oncoming && ahead > -10.0 &&
                               ahead < 3.0 * static_cast<double>( c.m_speed + std::max( 0.0f, carLead.m_speed ) ) );
    }
    for ( TrafficCar &c : m_cars )
    {
        if ( c.m_siren || c.m_animal || c.m_swim || c.m_oncoming ) continue;
        for ( const TrafficCar *e : sirens )
            if ( c.m_s - e->m_s > -8.0 && c.m_s - e->m_s < 160.0 ) c.m_yield = 2.0f;
    }

    // What lies or stands in the road after a collision: everyone, both ways, brakes and goes round it.
    struct Hazard
    {
        double m_s;                     // where along the road
        float  m_x, m_halfL, m_halfW;   // across, and how far it reaches
    };
    std::vector<Hazard> hazards;
    for ( const TrafficCar &c : m_cars )
        if ( c.m_state != WreckE::DRIVES )
        {
            const float sn = std::abs( std::sin( c.m_yaw ) ), cs = std::abs( std::cos( c.m_yaw ) );
            hazards.push_back( { c.m_s, c.m_x, 0.5f * ( c.m_length * cs + c.m_width * sn ),
                                 0.5f * ( c.m_width * cs + c.m_length * sn ) } );
        }
    for ( const Rider &r : m_riders ) hazards.push_back( { r.m_s, r.m_x, 0.9f, 0.45f } );

    // Drive.
    std::vector<float> gateRoom;   // how far each may still go to a closed level crossing
    gateQueue( m_gate, m_cars, gateRoom );
    packsStep( dt, track, carLead, ev );
    for ( TrafficCar &c : m_cars )
    {
        const bool       nearSecond = second && std::abs( second->m_s - c.m_s ) < std::abs( player.m_s - c.m_s );
        PlayerCar       &by = nearSecond ? *second : player;
        TrafficEvents   &byEv = nearSecond && secondEv ? *secondEv : ev;
        if ( c.m_swim && c.m_orbit > 0.0f )
        {
            // Round the circle, heading along it.
            c.m_orbitA += c.m_orbitW * dt;
            c.m_s = c.m_orbitS + static_cast<double>( c.m_orbit * std::cos( c.m_orbitA ) );
            c.m_x = c.m_orbit * std::sin( c.m_orbitA );
            c.m_yaw = std::atan2( std::cos( c.m_orbitA ) * c.m_orbitW, -std::sin( c.m_orbitA ) * c.m_orbitW );
            continue;
        }
        if ( c.m_swim )
        {
            c.m_s += static_cast<double>( c.m_speed ) * dt;
            c.m_x += c.m_vx * dt;
            continue;
        }
        const Segment &seg = track.segment( static_cast<long>( c.m_s / SegmentLength ) );
        const int      lanes = seg.m_lanes;
        if ( c.m_animal )
        {
            // Across the road at its own pace; cattle and sheep stop in the middle for a while.
            const PropKindE kind = models.m_traffic[static_cast<size_t>( c.m_model )].m_animal;
            if ( !c.m_waited && std::abs( c.m_x ) < 1.6f &&
                 ( kind == PropKindE::COW || kind == PropKindE::SHEEP || kind == PropKindE::YAK ) )
            {
                c.m_waited = true;
                if ( m_rng.chance( 0.5f ) ) c.m_wait = m_rng.range( 2.0f, 5.0f );
            }
            if ( c.m_wait > 0.0f )
                c.m_wait -= dt;
            else
                c.m_x += c.m_vx * dt;
            c.m_speed = approach( c.m_speed, 0.0f, 3.0f, dt );
            c.m_s += static_cast<double>( c.m_speed ) * dt;
            c.m_x += c.m_shove * dt;
            c.m_shove -= clampf( c.m_shove, -SlideFriction * dt, SlideFriction * dt );
            c.m_lane = std::abs( c.m_x ) < seg.m_halfWidth + 0.8f ? seg.laneAt( c.m_x ) : -1;
            if ( c.m_hitTimer > 0.0f ) c.m_hitTimer -= dt;
            continue;
        }
        if ( c.m_state != WreckE::DRIVES )
        {
            wreckStep( c, dt, track );
            continue;
        }
        if ( c.m_pack != 0 ) continue;   // packsStep() has driven it
        // The road gained or lost lanes (a fork widening or narrowing it): the lane is where the car is, not its number.
        if ( c.m_lanes != lanes )
        {
            if ( c.m_lanes != 0 )
            {
                c.m_lane = seg.laneAt( c.m_x );
                c.m_signalWait = 0.0f;   // the lane it came from is another number now
                c.m_signal = 0;
            }
            c.m_lanes = static_cast<uint8_t>( lanes );
        }
        if ( c.m_lane >= lanes ) c.m_lane = lanes - 1;
        // On a road of two directions each keeps to its half: the lanes lo..hi are this car's. Its fast lane is the
        // one at the middle of the road, its slow side its edge. `dir` is its way along the road.
        int       oncFirst = 0, oncLast = -1;
        const int onc = oncomingLanes( track, seg, oncFirst, oncLast );
        if ( c.m_oncoming && onc == 0 && !c.m_blind )
        {
            c.m_gone = true;   // no road for it any more (the setting was turned off)
            continue;
        }
        int lo = 0, hi = lanes - 1;
        if ( c.m_oncoming && onc > 0 )
        {
            lo = oncFirst;
            hi = oncLast;
        }
        else if ( onc > 0 )
        {
            ( oncFirst == 0 ? lo : hi ) = oncFirst == 0 ? oncLast + 1 : oncFirst - 1;
        }
        const double dir = c.m_oncoming ? -1.0 : 1.0;
        const bool   innerLow = onc > 0 ? ( oncFirst == 0 ) != c.m_oncoming : !keepLeft;
        const int    fastLane = innerLow ? lo : hi, slowLane = innerLow ? hi : lo;
        const float  slowSide = innerLow ? 1.0f : -1.0f;
        const double roomAt = c.m_oncoming ? c.m_s - 10.0 : c.m_s;   // laneFree looks further ahead than behind
        auto         closedAhead = [&]( int lane, double distance )
        { return laneClosedAhead( track, c.m_oncoming ? c.m_s - distance : c.m_s, lane, distance ); };
        const int laneBefore = c.m_lane;
        float     want = c.m_cruise;
        // Out of its half (the road became one of two directions, or roadworks sent it across): back as soon as it can.
        if ( ( c.m_lane < lo || c.m_lane > hi ) && c.m_overtake != 2 )
        {
            const int home = std::clamp( c.m_lane, lo, hi );
            if ( !closedAhead( home, 140.0 ) ) c.m_lane = home;
        }
        // Slow in time for the tight bends ahead (the hairpins of a pass).
        for ( double d = 0.0; d < 200.0; d += SegmentLength )
        {
            const float k =
                std::abs( track.segment( static_cast<long>( ( c.m_s + dir * d ) / SegmentLength ) ).m_curve );
            if ( k > 0.004f ) want = std::min( want, std::sqrt( 4.0f / k + 3.2f * static_cast<float>( d ) ) );
        }
        // The siren keeps to the fast lane, the others pull over to the slow side's edge.
        if ( c.m_siren && !closedAhead( fastLane, 150.0 ) ) c.m_lane = fastLane;
        if ( c.m_yield > 0.0f )
        {
            c.m_yield -= dt;
            want = c.m_cruise * 0.6f;
            if ( !closedAhead( slowLane, 120.0 ) ) c.m_lane = slowLane;
        }
        // A fork's two carriageways (from where the road widens for them): no changing to the other one. Nor to the
        // other half of a road of two directions.
        const bool median =
            seg.divided() || ( seg.m_flags & SEG_MEDIAN ) || ( ( seg.m_flags & SEG_FORK ) && lanes >= 4 && lanes % 2 == 0 );
        auto sameSide = [&]( int l ) { return !median || ( l * 2 < lanes ) == ( c.m_lane * 2 < lanes ); };
        auto ownLane = [&]( int l ) { return l >= lo && l <= hi && sameSide( l ); };
        // A look in the mirror first: no moving over in front of the player coming up fast in that lane, nor beside
        // the player (and what comes the other way not into the lane the player drives in).
        const float laneW = seg.laneWidth();
        auto        mirror = [&]( int l )
        {
            if ( std::abs( by.m_x - seg.laneX( l ) ) >
                 0.5f * ( laneW + by.m_spec.m_width ) )
                return true;
            const double ds = ( by.m_s - c.m_s ) * dir;   // the player ahead of it (> 0) or behind
            const double body = 0.5 * static_cast<double>( c.m_length + by.m_spec.m_length );
            if ( c.m_oncoming ) return ds < -body - 6.0 || ds > 220.0;
            if ( ds >= 0.0 ) return ds > body + 4.0;
            return -ds > body + 6.0 + 1.8 * static_cast<double>( std::max( 0.0f, by.m_speed - c.m_speed ) );
        };
        auto roomIn = [&]( int l ) { return laneFree( l, roomAt, &c ) && mirror( l ); };
        // A wedding convoy keeps to the slow lane, one behind the other.
        if ( c.m_convoy && c.m_yield <= 0.0f && c.m_lane != slowLane && !closedAhead( slowLane, 150.0 ) ) c.m_lane = slowLane;
        // Where the lines are a suggestion: now and then another lane, for no reason.
        if ( c.m_chaos && !c.m_swarm && c.m_yield <= 0.0f && m_rng.chance( dt * 0.12f ) )
        {
            const int l = c.m_lane + ( m_rng.chance( 0.5f ) ? 1 : -1 );
            if ( l >= 0 && l < lanes && ownLane( l ) && roomIn( l ) && !closedAhead( l, 100.0 ) ) c.m_lane = l;
        }
        // Closed lane ahead: move over, across the middle of a road of two directions if it must (what comes the other
        // way waits at the roadworks' end, and never crosses itself).
        if ( closedAhead( c.m_lane, 120.0 ) )
        {
            for ( int d : { -1, 1 } )
            {
                const int l = c.m_lane + d;
                if ( l >= 0 && l < lanes && ( c.m_oncoming ? ownLane( l ) : sameSide( l ) ) &&
                     !closedAhead( l, 140.0 ) && roomIn( l ) )
                {
                    c.m_lane = l;
                    break;
                }
            }
            if ( closedAhead( c.m_lane, 50.0 ) ) want = 6.0f;
        }
        // A slower car ahead: overtake or follow. The siren only slows behind whatever is still in its way.
        if ( c.m_siren )
        {
            auto inWay = [&]( double s, float x, float width, float speed )
            {
                const double gap = s - c.m_s;
                if ( gap > 0.0 && gap < 25.0 + c.m_speed * 0.8 &&
                     std::abs( x - c.m_x ) < ( width + c.m_width ) * 0.5f + 0.3f )
                    want = std::min( want, speed );
            };
            for ( const TrafficCar &o : m_cars )
                if ( &o != &c && !o.m_swim && !o.m_oncoming ) inWay( o.m_s, o.m_x, o.m_width, o.m_speed );
            inWay( by.m_s, by.m_x, by.m_spec.m_width, by.m_speed );
        }
        float braking = 1.6f;
        // Down before a speed bump or a ford, and it waits at an open bridge.
        const float habit = habitTrafficSpeed( track, c.m_s, dir, want, c.m_oncoming || m_bridgeBoth ? m_openBridge : -1.0 );
        if ( habit < want )
        {
            want = habit;
            braking = 3.5f;
        }
        if ( seg.divided() ) c.m_overtake = 0;   // nothing to overtake into but the barrier
        if ( c.m_oncoming && c.m_overtake > 0 )
        {
            // In a hurry behind slower traffic: out into the player's half to overtake it while nothing comes there
            // for a good while and the line down the middle is broken; back in when past, at once when something
            // comes (or, if it cannot yet, it drops back behind).
            const int    outLane = innerLow ? lo - 1 : hi + 1;
            const float  laneW2 = seg.m_halfWidth / static_cast<float>( lanes );   // half a lane
            const double body = 0.5 * static_cast<double>( c.m_length ) + 2.0;
            const TrafficCar *leader = nullptr;
            double            lead = 1e9;   // how far ahead of it (its way) the one it overtakes is
            for ( const TrafficCar &o : m_cars )
            {
                if ( &o == &c || !o.m_oncoming || o.m_animal || o.m_lane != fastLane ) continue;
                const double g = c.m_s - o.m_s;
                if ( g > -( body + 0.5 * o.m_length + 40.0 ) && g < 60.0 && std::abs( g ) < std::abs( lead ) )
                {
                    lead = g;
                    leader = &o;
                }
            }
            // How soon it would meet what drives the other way in the lane it overtakes in (the player too).
            float meet = 1e9f;
            auto  coming = [&]( double s, float x, float speed )
            {
                if ( std::abs( x - seg.laneX( outLane ) ) > laneW2 + 1.0f ) return;
                const double g = c.m_s - s;
                if ( g > -20.0 ) meet = std::min( meet, static_cast<float>( g ) / std::max( 5.0f, c.m_speed + speed ) );
            };
            if ( outLane >= 0 && outLane < lanes )
            {
                for ( const TrafficCar &o : m_cars )
                    if ( !o.m_oncoming && !o.m_animal && !o.m_swim && !o.m_gone ) coming( o.m_s, o.m_x, o.m_speed );
                coming( by.m_s, by.m_x, std::max( 0.0f, by.m_speed ) );
            }
            const float  toPlayer = c.m_s > by.m_s ? static_cast<float>( c.m_s - by.m_s ) /
                                                            std::max( 5.0f, c.m_speed + std::max( 0.0f, by.m_speed ) )
                                                      : 0.0f;
            const double ahead = std::min( 260.0, static_cast<double>( c.m_speed ) * 9.0 );
            bool         lined = false;   // a solid line on its way
            for ( double d = 0.0; d <= ahead && !lined; d += 10.0 )
                lined = track.noPassing( static_cast<long>( ( c.m_s - d ) / SegmentLength ) );
            if ( c.m_overtake == 1 )
            {
                // Out when it is held up, sees the way clear for a good while, and the player sees it coming.
                const bool held = leader && lead > 0.0 && lead < body + 0.5 * leader->m_length + 30.0 &&
                                  leader->m_speed < c.m_cruise - 4.0f;
                if ( held && outLane >= 0 && outLane < lanes && !lined && !closedAhead( outLane, 220.0 ) &&
                     meet > 5.5f && toPlayer > 4.0f && toPlayer < 13.0f )
                {
                    c.m_lane = outLane;
                    c.m_overtake = 2;
                }
            }
            else
            {
                const bool past = !leader || lead < -( body + 0.5 * leader->m_length + 5.0 );
                const bool danger = meet < 3.2f || outLane < 0 || outLane >= lanes;
                bool       room = true;   // its own lane free beside it
                for ( const TrafficCar &o : m_cars )
                    if ( &o != &c && o.m_oncoming && o.m_lane == fastLane &&
                         std::abs( o.m_s - c.m_s ) < body + 0.5 * o.m_length + 3.0 )
                        room = false;
                if ( ( past || danger ) && room )
                {
                    c.m_lane = fastLane;
                    c.m_overtake = 0;
                    c.m_dodge = 1.0f;   // back in smartly
                }
                else if ( danger && leader )
                {
                    want = std::min( want, leader->m_speed - 8.0f );   // drop back behind it
                    braking = 3.0f;
                }
            }
        }
        for ( const TrafficCar &o : m_cars )
        {
            if ( &o == &c || c.m_siren || ( c.m_swarm && o.m_swarm ) || o.m_state != WreckE::DRIVES ) continue;
            if ( o.m_oncoming && o.m_overtake == 2 && !c.m_oncoming && o.m_lane == c.m_lane )
            {
                // An overtaker coming at it in its lane: it slows to let it back in.
                const double gap = o.m_s - c.m_s;
                if ( gap > 0.0 && gap < 30.0 + 2.5 * static_cast<double>( c.m_speed + o.m_speed ) )
                    want = std::min( want, c.m_cruise * 0.5f );
                continue;
            }
            if ( !o.m_animal && o.m_oncoming != c.m_oncoming ) continue;   // the other direction's are not in its way
            const bool leaving = c.m_signalWait > 0.0f && o.m_lane == c.m_laneFrom && o.m_lane != c.m_lane;
            if ( o.m_lane != c.m_lane && !leaving ) continue;
            const double gap = ( o.m_s - c.m_s ) * dir;
            if ( gap > 0.0 && gap < 20.0 + c.m_speed * 1.2 && o.m_speed < want && !o.m_siren && c.m_yield <= 0.0f )
            {
                if ( leaving )
                {
                    // Still behind it until it has moved over.
                    want = std::min( want, o.m_speed - ( gap < 12.0 ? 3.0f : 0.0f ) );
                    continue;
                }
                // Overtaking on the side of its fast lane: the left, or the right where they keep left.
                const int l = c.m_lane + ( m_rng.chance( 0.8f ) == innerLow ? -1 : 1 );
                if ( !c.m_convoy && l >= 0 && l < lanes && ownLane( l ) && roomIn( l ) && !closedAhead( l, 100.0 ) )
                    c.m_lane = l;
                else
                    want = std::min( want, o.m_speed - ( gap < 12.0 ? 3.0f : 0.0f ) );
            }
        }
        const float reach = ( c.m_width + by.m_spec.m_width ) * 0.5f;
        const float apart = std::abs( by.m_x - c.m_x );
        // Whether it makes room is asked from its place in the lane, not from where it has moved to: else it would be
        // back as soon as it had made way, and over again, to and fro.
        const float homeX = c.m_signalWait > 0.0f || c.m_overtake == 2 ? c.m_x : seg.laneX( c.m_lane ) + c.m_xOff;
        const float apartHome = std::min( apart, std::abs( by.m_x - homeX ) );
        if ( c.m_oncoming && !c.m_blind && !seg.divided() )
        {
            // The player near its half, coming at it: it keeps to its edge to leave room. In its lane: it flashes its
            // lights and sounds its horn; and it brakes for a car that stands in its way.
            const double gap = c.m_s - by.m_s;
            const float  closing = c.m_speed + std::max( 0.0f, by.m_speed );
            if ( gap > 0.0 && gap < std::max( 70.0, 3.0 * static_cast<double>( closing ) ) && apartHome < reach + 1.3f )
                c.m_dodge = 1.2f;
            if ( gap > 0.0 && gap < std::max( 50.0, 2.2 * static_cast<double>( closing ) ) && apart < reach + 0.2f )
            {
                if ( c.m_flash <= 0.0f ) c.m_flash = 1.2f;
                if ( c.m_honk <= 0.0f && gap < 160.0 )
                {
                    c.m_honk = 4.0f;
                    if ( byEv.m_horn < 0.9f )
                    {
                        byEv.m_horn = 0.9f;
                        byEv.m_hornPan = clampf( ( c.m_x - by.m_x ) / 4.0f, -1.0f, 1.0f );
                        byEv.m_hornPitch = doppler( closing );
                    }
                }
            }
            if ( gap > 0.0 && gap < 12.0 + static_cast<double>( c.m_speed ) * 1.5 && apart < reach + 0.3f )
            {
                want = 0.0f;
                braking = 3.0f;
            }
            // Roadworks ahead of it: one lane for both directions, and it waits well before their end until the
            // others are through.
            for ( double d = 0.0; d < 90.0 && want > 0.0f; d += SegmentLength )
                if ( track.segment( static_cast<long>( ( c.m_s - d ) / SegmentLength ) ).m_blockedLanes ) want = 0.0f;
        }
        else if ( !c.m_oncoming && onc > 0 && !seg.divided() && meeting && !c.m_siren )
        {
            // The player squeezing past between it and what comes the other way: it keeps to its edge too.
            const double ds = by.m_s - c.m_s;
            if ( ds > -30.0 && ds < 12.0 && ( c.m_x - by.m_x ) * slowSide > 0.8f && apartHome < reach + 1.6f )
                c.m_dodge = 1.2f;
        }
        if ( c.m_flash > 0.0f ) c.m_flash -= dt;
        if ( c.m_stun > 0.0f )
        {
            c.m_stun -= dt;
            want = std::min( want, c.m_cruise * 0.4f );
            braking = std::max( braking, 3.0f );
        }
        // A crash or a fallen rider ahead: another lane if one is free, else round it, else stop before it.
        float round = 1e9f;   // where it steers to get round
        if ( !hazards.empty() && !c.m_blind )
        {
            const float   mine = seg.laneX( c.m_lane ) + c.m_xOff;
            const Hazard *near = nullptr;
            double        nearGap = 1e9;
            bool          blocked = false;   // something lies in the lane it steers for
            auto          ahead = [&]( const Hazard &h )
            { return ( h.m_s - c.m_s ) * dir - static_cast<double>( h.m_halfL + c.m_length * 0.5f ); };
            auto seen = [&]( const Hazard &h )
            {
                const double gap = ahead( h );
                return gap < 14.0 + 2.2 * static_cast<double>( c.m_speed ) &&
                       gap > -static_cast<double>( 2.0f * h.m_halfL + c.m_length );
            };
            for ( const Hazard &h : hazards )
            {
                const float clear = h.m_halfW + c.m_width * 0.5f + 0.35f;
                const bool  inLane = std::abs( h.m_x - mine ) < clear;
                blocked = blocked || ( inLane && seen( h ) );
                if ( seen( h ) && ahead( h ) < nearGap && ( inLane || std::abs( h.m_x - c.m_x ) < clear - 0.25f ) )
                {
                    near = &h;
                    nearGap = ahead( h );
                }
            }
            if ( near )
            {
                const float clear = near->m_halfW + c.m_width * 0.5f + 0.35f;
                bool        other = false;
                for ( int d : { -1, 1 } )
                {
                    const int l = c.m_lane + d;
                    // Only out of a lane that is itself blocked: on the way to a free one it keeps to that.
                    if ( !blocked || other || l < 0 || l >= lanes || !ownLane( l ) || closedAhead( l, 80.0 ) ||
                         !roomIn( l ) )
                        continue;
                    const float x = seg.laneX( l ) + c.m_xOff;
                    auto        taken = [&]( const Hazard &h )
                    { return seen( h ) && std::abs( h.m_x - x ) < h.m_halfW + c.m_width * 0.5f + 0.35f; };
                    if ( std::any_of( hazards.begin(), hazards.end(), taken ) ) continue;
                    c.m_lane = l;
                    other = true;
                }
                if ( blocked && !other )
                {
                    // Round it within its half (a wheel over the middle at most).
                    const float low = seg.laneX( lo ) - laneW * 0.5f;
                    const float high = seg.laneX( hi ) + laneW * 0.5f;
                    const float side = c.m_x >= near->m_x ? 1.0f : -1.0f;
                    for ( float s : { side, -side } )
                    {
                        const float x = near->m_x + s * ( clear + 0.1f );
                        const float over = seg.divided() ? 0.0f : 0.8f;
                        if ( round < 1e8f || x < low + c.m_width * 0.5f - over || x > high - c.m_width * 0.5f + over ||
                             std::abs( x ) > seg.m_halfWidth - c.m_width * 0.5f + 0.5f )
                            continue;
                        // Not into what lies beside it.
                        auto beside = [&]( const Hazard &h )
                        {
                            return std::abs( h.m_s - near->m_s ) <
                                       static_cast<double>( h.m_halfL + near->m_halfL + c.m_length ) &&
                                   std::abs( h.m_x - x ) < h.m_halfW + c.m_width * 0.5f;
                        };
                        if ( std::any_of( hazards.begin(), hazards.end(), beside ) ) continue;
                        round = x;
                    }
                }
                if ( std::abs( near->m_x - c.m_x ) < clear - 0.25f && nearGap > -1.0 )
                {
                    const float room = std::max( 0.0f, static_cast<float>( nearGap ) - 2.0f );
                    // It creeps on only where there is a way: else it comes to a stop behind.
                    const bool way = !blocked || other || round < 1e8f;
                    want = std::min( want, std::sqrt( 10.0f * room ) + ( way ? 3.0f : 0.0f ) );
                    braking = 6.0f;
                }
            }
        }
        // A pack is not changed lanes into nor run into: whoever cannot pass the whole of it stays behind, in time.
        for ( const TrafficCar &o : m_cars )
        {
            if ( o.m_pack == 0 || o.m_oncoming != c.m_oncoming || std::abs( o.m_x - c.m_x ) > 0.5f * ( o.m_width + c.m_width ) + 0.3f )
                continue;
            const double gap = ( o.m_s - c.m_s ) * dir;
            if ( gap <= 0.0 || gap > 20.0 + c.m_speed * 2.0 ) continue;
            const float free = static_cast<float>( gap ) - 0.5f * ( c.m_length + o.m_length ) - 2.0f;
            want = std::min( want, o.m_speed + free * 0.3f );
            if ( want < c.m_speed - 2.0f ) braking = std::max( braking, 6.0f );
        }
        // A closed level crossing: up to the line, or to the one waiting before it.
        if ( const size_t i = static_cast<size_t>( &c - m_cars.data() ); i < gateRoom.size() && gateRoom[i] < 1e8f )
        {
            const float stop = std::sqrt( 2.0f * 4.0f * std::max( 0.0f, gateRoom[i] - 1.0f ) );
            if ( stop < want )
            {
                want = stop;
                braking = std::max( braking, 9.0f );
                c.m_overtake = 0;
            }
        }
        c.m_braking = want < c.m_speed - 1.5f;
        c.m_speed = approach( c.m_speed, std::max( 0.0f, want ), want < c.m_speed ? braking : 0.5f, dt );
        // A plough keeps to the lane it clears.
        if ( c.m_plough == 2 && !closedAhead( laneBefore, 120.0 ) ) c.m_lane = laneBefore;
        // Before it changes lanes a car indicates for a moment and only then moves over (where the lines are a
        // suggestion nobody does, and whoever makes way for a siren or a flash of the headlights goes at once).
        if ( c.m_lane != laneBefore && !c.m_chaos && !c.m_siren && c.m_yield <= 0.0f )
        {
            c.m_signal = c.m_lane > laneBefore ? 1 : -1;
            if ( c.m_signalWait <= 0.0f ) c.m_laneFrom = laneBefore;
            c.m_signalWait = 0.55f;
        }
        if ( c.m_yield > 0.0f )
        {
            c.m_signal = slowSide > 0.0f ? 1 : -1;
            c.m_signalWait = 0.0f;
        }
        if ( c.m_signalWait > 0.0f ) c.m_signalWait -= dt;
        const int laneNow = c.m_signalWait > 0.0f ? std::clamp( c.m_laneFrom, 0, lanes - 1 ) : c.m_lane;
        float     target = seg.laneX( laneNow ) + c.m_xOff;
        if ( c.m_chaos ) target += std::sin( m_clock * 0.3f + c.m_weave ) * ( c.m_swarm ? 0.4f : 0.75f );
        target = clampf( target, -seg.m_halfWidth + c.m_width * 0.5f, seg.m_halfWidth - c.m_width * 0.5f );
        const float edge = seg.m_halfWidth - c.m_width * 0.5f + 0.5f;   // as far out as the verge allows
        if ( c.m_yield > 0.0f )
            target = slowSide * edge;
        else if ( c.m_siren && lanes == 1 )
            target = -slowSide * seg.m_halfWidth * 0.4f;
        else if ( c.m_siren && lo == hi )
            target = slowSide * seg.m_halfWidth * 0.22f;   // its half has one lane: along the middle of the road
        else if ( c.m_dodge > 0.0f )
            target = slowSide > 0.0f ? std::min( target + 1.1f, edge ) : std::max( target - 1.1f, -edge );
        if ( c.m_dodge > 0.0f ) c.m_dodge -= dt;
        if ( seg.m_flags & SEG_FORK )
        {
            // On the carriageway the player did not take: follow it as it turns away, then leave.
            const Fork   fork = track.fork( seg.m_stage );
            const double v = c.m_s - fork.m_at - ForkMedian;
            if ( fork.m_chosen != 0 && v > 0.0 && c.m_x * static_cast<float>( fork.m_chosen ) < 0.0f )
            {
                const double w = std::min( v, ForkPeel ) / ForkPeel;
                target = static_cast<float>( -fork.m_chosen ) * static_cast<float>( 3.0 + 130.0 * w * w );
                c.m_x = target;
                c.m_gone = v > ForkPeel;
            }
        }
        if ( round < 1e8f ) target = round;
        // Making room it moves over smartly, round something in its way quicker still; but nothing on wheels starts or
        // stops moving across the road from one moment to the next.
        const bool  swerve = round < 1e8f;
        const float quick = swerve ? 2.0f : c.m_dodge > 0.0f ? 1.5f : 1.0f;
        const float across = clampf( ( target - c.m_x ) * 1.3f * quick, -2.6f * quick, 2.6f * quick );
        const float gather = ( swerve ? 16.0f : c.m_dodge > 0.0f ? 7.0f : 4.5f ) * dt;
        c.m_vx += clampf( across - c.m_vx, -gather, gather );
        c.m_x += ( c.m_vx + c.m_shove ) * dt;
        c.m_shove -= clampf( c.m_shove, -SlideFriction * dt, SlideFriction * dt );
        // A two-wheeler that was touched wobbles.
        c.m_roll = c.m_hitTimer > 0.0f && models.m_traffic[static_cast<size_t>( c.m_model )].m_twoWheeler
                       ? std::sin( c.m_hitTimer * 14.0f ) * 0.22f * c.m_hitTimer
                       : 0.0f;
        if ( c.m_signal != 0 && c.m_signalWait <= 0.0f && c.m_yield <= 0.0f && std::abs( target - c.m_x ) < 0.3f )
            c.m_signal = 0;   // arrived in its lane
        c.m_yaw = std::atan2( c.m_vx, static_cast<float>( dir ) * std::max( c.m_speed, 5.0f ) );
        c.m_s += dir * static_cast<double>( c.m_speed ) * dt;
        if ( c.m_hitTimer > 0.0f ) c.m_hitTimer -= dt;
    }

    // Nothing is left on the rails under a train (there should be nothing: a test counts).
    if ( m_gate.m_on && m_gate.m_train )
        m_gate.m_cleared += static_cast<int>( std::erase_if(
            m_cars, [&]( const TrafficCar &c )
            { return !c.m_swim && std::abs( c.m_s - m_gate.m_s ) < static_cast<double>( 1.0f + 0.4f * c.m_length ); } ) );
    collide( dt, track, models, ev );
    ridersStep( dt, track, player, second );
    meetPacks( dt, player, ev );
    greetStep( dt, player, models, ev );

    // Contact with the player, overtakes, near misses: once for each car on the road.
    const auto contact = [&]( PlayerCar &who, TrafficEvents &out, bool again )
    {
    const float pl = who.m_spec.m_length, pw = who.m_spec.m_width;
    for ( TrafficCar &c : m_cars )
    {
        if ( c.m_swim ) continue;
        bool &passed = again ? c.m_passed2 : c.m_passed;
        if ( again && !c.m_known2 )
        {   // New to the second player: already behind is no overtake.
            c.m_known2 = true;
            passed = who.m_s - c.m_s > 0.5 * ( pl + c.m_length );
        }
        const double ds = who.m_s - c.m_s;
        const float dx = who.m_x - c.m_x;
        const float halfL = ( pl + c.m_length ) * 0.5f;
        const float  halfW = ( pw + c.m_width ) * 0.5f * 0.92f;
        const bool   lowEnough = !who.m_airborne || who.m_y - track.surfaceHeight( who.m_s, who.m_x ) < 1.2;
        PlayerHit hit;
        CrashBody other = body( c, models );
        if ( c.m_down )
        {
            // A two-wheeler that lies there is no puck to push along: a short bump knocks it aside.
            CrashContact touch;
            if ( lowEnough && c.m_hitTimer <= 0.0f && std::abs( ds ) < halfL + 4.0f &&
                 crashContact( playerBody( who ), other, touch, dt ) )
            {
                const float side = dx <= 0.0f ? 1.0f : -1.0f;
                const float dir = c.m_oncoming ? -1.0f : 1.0f;
                c.m_state = WreckE::LOOSE;
                c.m_speed = dir * std::max( c.along(), std::min( 6.0f, who.m_speed * 0.25f ) );
                c.m_vx = side * 4.0f;
                c.m_spin = side * 2.0f;
                c.m_hitTimer = 1.0f;
                who.m_speed -= std::min( 1.0f, who.m_speed * 0.03f );
                out.m_hit = std::max( out.m_hit, 0.25f );
                note( CrashEvent{ c.m_s, c.m_x, 3.0f, CrashKindE::SCOOTER }, other.m_vs, out );
            }
            continue;
        }
        if ( lowEnough && std::abs( ds ) < halfL + 4.0f && crashPlayer( who, other, dt, hit ) )
        {
            const bool wasDown = c.m_down;
            struck( c, other, hit.m_dvs, hit.m_dvx, track, models );
            c.m_hitTimer = 1.5f;
            packTouched( c, out );
            if ( hit.m_change > 0.4f )
            {
                const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
                out.m_hit = std::max( out.m_hit, clampf( 0.22f + hit.m_change / 18.0f, 0.0f, 1.0f ) );
                if ( c.m_oncoming && hit.m_crash )
                {
                    out.m_hit = 1.0f;
                    ++out.m_headOn;
                }
                who.m_shake = std::max( who.m_shake, out.m_hit );
                note( CrashEvent{ hit.m_s, hit.m_x, hit.m_change,
                                  c.m_animal                  ? CrashKindE::ANIMAL
                                  : vm.m_twoWheeler || wasDown ? CrashKindE::SCOOTER
                                  : vm.m_truck                 ? CrashKindE::LORRY
                                                               : CrashKindE::CAR },
                      other.m_vs, out );
                if ( !c.m_animal && !c.m_siren && !c.m_down && c.m_honk <= 0.0f )
                {
                    // Hit, it honks.
                    c.m_honk = 3.0f;
                    out.m_horn = 1.0f;
                    out.m_hornPan = clampf( -dx / 4.0f, -1.0f, 1.0f );
                    out.m_hornPitch = doppler( ds > 0.0 ? c.along() - who.m_speed : who.m_speed - c.along() );
                }
            }
        }
        if ( !again && c.m_honk > 0.0f ) c.m_honk -= dt;
        // Whether it comes by beyond a barrier: then it is only seen and heard going by.
        const bool beyond = c.m_oncoming && track.segment( static_cast<long>( c.m_s / SegmentLength ) ).divided();
        if ( !again && c.m_chaos && !c.m_animal && !c.m_siren && !beyond && c.m_honk <= 0.0f && std::abs( ds ) < 40.0 &&
             std::abs( dx ) < 5.0f && m_rng.chance( dt * 0.35f ) )
        {
            // Where everyone honks: at the player close by, for being there.
            c.m_honk = m_rng.range( 4.0f, 9.0f );
            const float strength = 0.35f + 0.5f * ( 1.0f - static_cast<float>( std::abs( ds ) ) / 40.0f );
            if ( strength > out.m_horn )
            {
                out.m_horn = strength;
                out.m_hornPan = clampf( -dx / 4.0f, -1.0f, 1.0f );
                out.m_hornPitch = doppler( ds > 0.0 ? c.m_speed - who.m_speed : who.m_speed - c.m_speed );
            }
        }
        if ( c.m_animal ) continue;
        if ( c.m_state != WreckE::DRIVES )
        {
            passed = ds > halfL;   // what has crashed is no overtake and no close call
            continue;
        }
        if ( c.m_oncoming )
        {
            // Gone by: no overtake. Missed close and fast it is a close call; and the air thumps as it passes.
            if ( !passed && ds > halfL )
            {
                passed = true;
                if ( !beyond ) ++out.m_met;
                const float closing = who.m_speed + c.m_speed;
                if ( !beyond && std::abs( dx ) < halfW + 1.2f && who.m_speed > 30.0f && c.m_hitTimer <= 0.0f &&
                     who.m_crashTimer <= 0.0f )
                    ++out.m_closeCalls;
                if ( !beyond && models.m_traffic[static_cast<size_t>( c.m_model )].m_truck && std::abs( dx ) < 5.5f &&
                     closing > 22.0f && !who.m_airborne )
                {
                    // A lorry or a bus: its blast shoves the car a little away from it.
                    const float k = clampf( ( closing - 22.0f ) / 30.0f + 0.3f, 0.3f, 1.0f ) * ( 1.0f - std::abs( dx ) / 6.5f );
                    out.m_gust = std::max( out.m_gust, k );
                    who.m_vx += ( dx >= 0.0f ? 1.0f : -1.0f ) * 1.5f * k;
                    who.m_shake = std::max( who.m_shake, 0.35f * k );
                }
                const float strength = 0.8f * clampf( closing / 50.0f, 0.2f, 1.0f ) * ( 1.0f - std::abs( dx ) / 10.0f );
                if ( std::abs( dx ) < 9.0f && closing > 8.0f && strength > out.m_whoosh )
                {
                    out.m_whoosh = strength;
                    out.m_whooshPan = clampf( -dx / 4.0f, -1.0f, 1.0f );
                    out.m_whooshPitch = clampf( 0.7f + closing / 80.0f, 0.7f, 1.6f );
                }
            }
            continue;
        }
        if ( !passed && ds > halfL )
        {
            passed = true;
            if ( !c.m_kerb ) ++out.m_overtakes;
            if ( std::abs( dx ) < halfW + 1.4f && who.m_speed > 30.0f && c.m_hitTimer <= 0.0f ) ++out.m_nearMisses;
            const float rel = who.m_speed - c.m_speed;
            if ( std::abs( dx ) < 9.0f && rel > 8.0f )
            {
                const float strength = clampf( rel / 50.0f, 0.2f, 1.0f ) * ( 1.0f - std::abs( dx ) / 10.0f );
                if ( strength > out.m_whoosh )
                {
                    out.m_whoosh = strength;
                    out.m_whooshPan = clampf( -dx / 4.0f, -1.0f, 1.0f );
                    out.m_whooshPitch = clampf( 0.7f + rel / 80.0f, 0.7f, 1.6f );
                }
            }
        }
        else if ( passed && ds < -halfL )
        {
            passed = false;
            if ( c.m_siren && std::abs( dx ) > halfW + 0.6f && who.m_speed > 3.0f ) ++out.m_gaveWay;
        }
    }
    };
    contact( player, ev, false );
    if ( second && secondEv ) contact( *second, *secondEv, true );
    std::erase_if(
        m_cars,
        [&]( const TrafficCar &c )
        {
            const bool across =
                c.m_animal && c.m_x * c.m_vx > 0.0f &&
                std::abs( c.m_x ) > track.segment( static_cast<long>( c.m_s / SegmentLength ) ).m_halfWidth + 9.0f;
            const Crossing xc = c.m_swim ? Crossing() : track.crossingAt( c.m_s );
            const bool aboard = xc.m_type != CrossingE::NONE && c.m_s > xc.m_board - 25.0 && c.m_s < xc.m_land - 20.0;
            return across || aboard || c.m_gone || ( c.m_swim && std::abs( c.m_x ) > 160.0f ) ||
                   c.m_s < carTrail.m_s - ( c.m_siren || c.m_pack ? 400.0 : 140.0 ) || c.m_s > carLead.m_s + 1700.0;
        } );

    weddingStep( dt, carLead, ev );
    weddingSpawn( track, carLead, models );
    ploughStep( track, carLead, models );

    // Cones and boards.
    const auto cones = [&]( PlayerCar &who, TrafficEvents &out, bool again )
    {
    const float      pl = who.m_spec.m_length, pw = who.m_spec.m_width;
    const TrackFrame pf = track.frameAt( who.m_s );
    for ( Obstacle &o : m_obstacles )
    {
        if ( o.m_knocked && again ) continue;
        if ( o.m_knocked )
        {
            o.m_life += dt;
            o.m_vel.y -= 9.81f * dt;
            o.m_pos.m_x += static_cast<double>( o.m_vel.x * dt );
            o.m_pos.m_y += static_cast<double>( o.m_vel.y * dt );
            o.m_pos.m_z += static_cast<double>( o.m_vel.z * dt );
            o.m_angle += o.m_spinRate * dt;
            if ( o.m_pos.m_y < o.m_groundY && o.m_vel.y < 0.0f )
            {
                o.m_pos.m_y = o.m_groundY;
                o.m_vel = Vector3{ o.m_vel.x * 0.6f, -o.m_vel.y * 0.35f, o.m_vel.z * 0.6f };
                o.m_spinRate *= 0.6f;
            }
            continue;
        }
        const double ds = who.m_s - o.m_s;
        const float  dx = who.m_x - o.m_x;
        const float  reachL = pl * 0.5f + ( o.m_kind ? 0.3f : 0.25f );
        const float  reachW = pw * 0.5f + ( o.m_kind ? 1.0f : 0.25f );
        if ( std::abs( ds ) < reachL && std::abs( dx ) < reachW && !who.m_airborne )
        {
            o.m_knocked = true;
            o.m_pos = track.pointAt( o.m_s, o.m_x, 0.0f );
            o.m_groundY = static_cast<float>( o.m_pos.m_y );
            const float side = dx >= 0.0f ? -1.0f : 1.0f;
            o.m_vel = Vector3Add( Vector3Scale( pf.m_forward, who.m_speed * m_rng.range( 0.7f, 1.0f ) ),
                                  Vector3Add( Vector3{ 0, m_rng.range( 3.0f, 7.0f ), 0 },
                                              Vector3Scale( pf.m_right, side * m_rng.range( 1.0f, 5.0f ) ) ) );
            o.m_axis =
                Vector3Normalize( Vector3{ m_rng.range( -1, 1 ), m_rng.range( -0.3f, 0.3f ), m_rng.range( -1, 1 ) } );
            o.m_spinRate = m_rng.range( 8.0f, 16.0f );
            who.m_speed *= o.m_kind ? 0.82f : 0.97f;
            who.m_shake = std::max( who.m_shake, o.m_kind ? 0.5f : 0.18f );
            ++out.m_cones;
        }
    }
    };
    cones( player, ev, false );
    if ( second && secondEv ) cones( *second, *secondEv, true );
    std::erase_if( m_obstacles, [&]( const Obstacle &o )
                   { return o.m_life > 3.0f || ( !o.m_knocked && o.m_s < carTrail.m_s - 60.0 ); } );

    // The machines stand fast: whoever drives into the closed lane glances off towards the open road. The space runs
    // on behind the machine, over the one who works there.
    const auto machines = [&]( PlayerCar &who )
    {
    const float pl = who.m_spec.m_length, pw = who.m_spec.m_width;
    for ( Worksite &w : m_sites )
    {
        const double ds = who.m_s - w.m_s;
        const float  reach = pw * 0.5f + WorksMachineHalfW;
        const float  dx = ( who.m_x - w.m_x ) * w.m_open;
        if ( who.m_airborne || ds < -pl * 0.5f - WorksMachineHalfL || ds > pl * 0.5f + 3.6f || std::abs( dx ) >= reach )
            continue;
        who.m_x = w.m_x + w.m_open * reach;
        if ( !w.m_hit )
        {
            w.m_hit = true;
            who.m_speed *= 0.6f;
            who.m_shake = std::max( who.m_shake, 0.7f );
        }
    }
    };
    machines( player );
    if ( second ) machines( *second );
    std::erase_if( m_sites, [&]( const Worksite &w ) { return w.m_s < carTrail.m_s - 60.0; } );
    std::erase_if( m_workers, [&]( const WorkPerson &w ) { return w.m_s < carTrail.m_s - 60.0; } );
}

}   // namespace sunstreak
