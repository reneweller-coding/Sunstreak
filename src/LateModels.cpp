/**
 * @file LateModels.cpp
 * @brief What drives and what runs on rails is built only where it is wanted: the traffic of a place and the trains are
 *        built on two threads of their own when a stage asks for them, and uploaded on the main thread.
 *
 * Every vehicle has its slot in Models::m_traffic from the start, and the picks of the traffic (Traffic.cpp) name slots,
 * never meshes: which vehicle comes is the same however far the building is. Only the meshes, and the sizes that come
 * from them, arrive later, and needTraffic() waits for them before a race spawns a vehicle of a place.
 *
 * @author Rene Weller
 */
#include "Models.h"

#include "Clubs.h"
#include "Crash.h"
#include "Data.h"
#include "Customs.h"
#include "Drives.h"
#include "MemLog.h"
#include "Riders.h"
#include "Traffic.h"
#include "Train.h"
#include "Vehicles.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>

namespace sunstreak
{

namespace
{

constexpr int BuilderThreads = 2;   ///< how many threads build

/** @brief The meshes of one item as a builder thread leaves them. */
struct LateBuilt
{
    MeshBuilder m_meshes[4];        ///< a vehicle: near, far, bare near, bare far; a train: power car, coach
    float       m_length = 4.0f;    ///< a vehicle's, from its mesh (m)
    float       m_width = 1.8f;     ///< and its width
    Vector3     m_shift{};          ///< what centring took off a shape
};

/** @brief One thing that can be wanted: a vehicle's slot, or a train. */
struct LateItem
{
    bool                       m_queued = false;   ///< it has been asked for (main thread only)
    bool                       m_ready = false;    ///< it is on the card (main thread only)
    uint32_t                   m_used = 0;         ///< the stage it was last asked for in (main thread only)
    std::unique_ptr<LateBuilt> m_built;            ///< built and not yet uploaded (under the mutex)
};

/**
 * @brief The lamps and the rider's colours of a driven two-wheeler: a scooter's, else a motorbike's, at the origin of
 *        its shape, moved as the shape was to centre it.
 * @param[in]     shape  the shape
 * @param[in]     shift  what centring took off
 * @param[in,out] vm     the model
 */
void twoWheelerOf( const DataShape &shape, Vector3 shift, VehicleModel &vm )
{
    bool scooter = false;
    int  riders = 0;
    for ( std::string_view line : shape.m_lines )
    {
        const std::vector<std::string> w = splitLine( std::string( line ), ' ' );
        scooter = scooter || w.front() == "scooter";
        if ( w.front() == "load" && w.size() > 1 ) vm.m_load = static_cast<uint8_t>( loadKind( w[1] ) );
        if ( riders >= 2 || w.front() != "person" ) continue;
        Color &shirt = riders ? vm.m_shirt2 : vm.m_shirt, &helmet = riders ? vm.m_helmet2 : vm.m_helmet;
        vm.m_pillion = ++riders == 2;
        auto colour = []( const std::string &word )
        {
            const unsigned long v = std::strtoul( word.c_str(), nullptr, 16 );
            return Color{ static_cast<unsigned char>( ( v >> 16 ) & 255 ),
                          static_cast<unsigned char>( ( v >> 8 ) & 255 ), static_cast<unsigned char>( v & 255 ), 255 };
        };
        for ( size_t i = 1; i + 1 < w.size(); ++i )
        {
            if ( w[i] == "helmet" ) helmet = colour( w[i + 1] );
            if ( w[i] == "top" && i + 2 < w.size() ) shirt = colour( w[i + 2] );
        }
    }
    auto moved = [&]( Vector3 at ) { return Vector3{ at.x, at.y, at.z - shift.z }; };
    vm.m_tailLamp = moved( scooter ? ScooterTailLamp : Vector3{ 0.0f, 0.68f, -0.83f } );
    vm.m_turnRear = moved( scooter ? ScooterTurnRear : Vector3{ 0.12f, 0.68f, -0.8f } );
    vm.m_turnFront = moved( scooter ? ScooterTurnFront : Vector3{ 0.3f, 1.03f, 0.42f } );
    vm.m_headLamp = moved( scooter ? ScooterHeadLamp : Vector3{ 0.0f, 0.94f, 0.62f } );
}

}   // namespace

/**
 * @brief The items, the queue and the threads that work it. The items are, in the order of their slots, the everyday
 *        two-wheelers, the everyday cars and the data shapes that drive; behind them one per train line.
 */
struct LateBuild
{
    std::vector<Ride>                     m_rides;     ///< the two-wheelers
    std::vector<std::pair<BodyE, int>>    m_combos;    ///< the everyday cars: body and paint
    std::vector<std::pair<int, int>>      m_sigs;      ///< the shapes that drive: signature and paint
    size_t                                m_vehicles = 0;   ///< how many items are vehicles
    std::vector<LateItem>                 m_items;     ///< all of them
    std::vector<char>                     m_wanted;    ///< per place: its vehicles are asked for
    std::vector<char>                     m_needed;    ///< per place: its vehicles are all on the card
    uint32_t                              m_stage = 1;   ///< counts the stages (nextStage())
    size_t                                m_sweep = SIZE_MAX;   ///< the next item dropOld() looks at
    std::array<MeshBuilder, static_cast<size_t>( BodyE::COUNT ) * 2>   m_templates;   ///< everyday bodies, near and far
    std::array<std::once_flag, static_cast<size_t>( BodyE::COUNT )>    m_once;        ///< each built once

    std::mutex               m_mutex;       ///< guards the queue, m_done and the items' m_built
    std::condition_variable  m_work;        ///< there is work, or it is time to stop
    std::condition_variable  m_finished;    ///< an item is done
    std::deque<size_t>       m_todo;        ///< items to build, the next first
    std::deque<size_t>       m_done;        ///< items built, to upload
    int                      m_running = 0;    ///< items being built
    bool                     m_stop = false;   ///< the threads are to end
    std::vector<std::thread> m_threads;        ///< started with the first item

    LateBuild() = default;
    LateBuild( const LateBuild & ) = delete;
    LateBuild &operator=( const LateBuild & ) = delete;

    /** @brief Drops what is queued and ends the threads. */
    ~LateBuild()
    {
        {
            const std::lock_guard<std::mutex> lock( m_mutex );
            m_stop = true;
            m_todo.clear();
        }
        m_work.notify_all();
        for ( std::thread &t : m_threads ) t.join();
    }

    /**
     * @brief Puts an item in the queue, unless it was already asked for.
     * @param[in] i  the item
     */
    void want( size_t i )
    {
        m_items[i].m_used = m_stage;
        if ( m_items[i].m_queued ) return;
        m_items[i].m_queued = true;
        {
            const std::lock_guard<std::mutex> lock( m_mutex );
            m_todo.push_back( i );
        }
        if ( m_threads.empty() )
            for ( int k = 0; k < BuilderThreads; ++k ) m_threads.emplace_back( [this] { work(); } );
        m_work.notify_one();
    }

    /**
     * @brief Puts items at the head of the queue and waits until they are built.
     * @param[in] items  the items, each asked for and not yet on the card
     */
    void wait( const std::vector<size_t> &items )
    {
        std::unique_lock<std::mutex> lock( m_mutex );
        for ( auto i = items.rbegin(); i != items.rend(); ++i )
            if ( const auto at = std::find( m_todo.begin(), m_todo.end(), *i ); at != m_todo.end() )
            {
                m_todo.erase( at );
                m_todo.push_front( *i );
            }
        m_finished.wait( lock,
                         [&]
                         {
                             return std::all_of( items.begin(), items.end(),
                                                 [&]( size_t i ) { return m_items[i].m_built != nullptr; } );
                         } );
    }

    /** @brief Drops what is queued and waits for what is being built: the data files may be read again after it. */
    void halt()
    {
        std::unique_lock<std::mutex> lock( m_mutex );
        for ( size_t i : m_todo ) m_items[i].m_queued = false;
        m_todo.clear();
        m_finished.wait( lock, [&] { return m_running == 0; } );
    }

    /** @brief A builder thread: one item after the other. */
    void work()
    {
        std::unique_lock<std::mutex> lock( m_mutex );
        while ( true )
        {
            m_work.wait( lock, [&] { return m_stop || !m_todo.empty(); } );
            if ( m_stop ) return;
            const size_t i = m_todo.front();
            m_todo.pop_front();
            ++m_running;
            lock.unlock();
            std::unique_ptr<LateBuilt> built = build( i );
            lock.lock();
            --m_running;
            m_items[i].m_built = std::move( built );
            m_done.push_back( i );
            m_finished.notify_all();
        }
    }

    /**
     * @brief Builds one item's meshes (it reads the data files' caches only).
     * @param[in] i  the item
     * @return them
     */
    std::unique_ptr<LateBuilt> build( size_t i )
    {
        auto         out = std::make_unique<LateBuilt>();
        const size_t cars = m_rides.size(), shapes = cars + m_combos.size();
        if ( i < cars )
        {   // Near, far, and both again without the riders.
            for ( size_t k = 0; k < 4; ++k )
            {
                buildRide( out->m_meshes[k], m_rides[i], k & 1 ? CarDetailE::FAR : CarDetailE::NEAR, ( k & 2 ) == 0 );
                out->m_meshes[k].tagWheels();
            }
        }
        else if ( i < shapes )
        {
            const auto [body, paint] = m_combos[i - cars];
            const size_t b = static_cast<size_t>( body );
            std::call_once( m_once[b],
                            [&]
                            {
                                for ( size_t far = 0; far < 2; ++far )
                                {
                                    buildEveryday( m_templates[b * 2 + far], body,
                                                   far ? CarDetailE::FAR : CarDetailE::NEAR );
                                    m_templates[b * 2 + far].tagWheels();
                                }
                            } );
            const EverydayPaint &col = everydayData().m_paints[static_cast<size_t>( paint )];
            const Color          keys[3] = { col.m_body, col.m_roof, col.m_body };
            for ( size_t far = 0; far < 2; ++far )
                out->m_meshes[far].append( m_templates[b * 2 + far], Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1.0f, keys );
            float x = 0.0f, lo = 0.0f, hi = 0.0f;
            const std::vector<float> &v = out->m_meshes[0].positions();
            for ( size_t p = 0; p + 2 < v.size(); p += 3 )
            {
                if ( v[p + 1] < 0.9f ) x = std::max( x, std::abs( v[p] ) );
                lo = std::min( lo, v[p + 2] );
                hi = std::max( hi, v[p + 2] );
            }
            out->m_length = hi - lo;
            out->m_width = 2.0f * x;
        }
        else if ( i < m_vehicles )
        {
            const auto [s, paint] = m_sigs[i - shapes];
            const SignatureShape &sig = signatureShapes()[static_cast<size_t>( s )];
            const DataShape      &shape = dataShapes()[static_cast<size_t>( sig.m_shape )];
            for ( int k = 0; k < ( sig.m_twoWheeler ? 4 : 2 ); ++k )
            {
                DrivenShape made = buildDriven( shape, sig, static_cast<size_t>( paint ), ( k & 1 ) != 0, ( k & 2 ) != 0 );
                made.m_mesh.tagWheels();
                if ( k == 0 )
                {
                    out->m_length = made.m_length;
                    out->m_width = made.m_width;
                    out->m_shift = made.m_shift;
                }
                out->m_meshes[k] = std::move( made.m_mesh );
            }
        }
        else
        {
            const std::string name = "TRAIN_" + trainLines()[i - m_vehicles].m_name;
            for ( int part = 0; part < 2; ++part )
                for ( const DataShape &d : dataShapes() )
                    if ( d.m_name == ( part ? name + "_COACH" : name ) )
                    {
                        buildDataShape( out->m_meshes[part], d );
                        break;
                    }
        }
        for ( MeshBuilder &m : out->m_meshes ) m.weld();
        return out;
    }
};

namespace
{

/**
 * @brief The members of every club, for each part of the world some place of its own has.
 * @return ClubVariants of each (club, fleet) pair, the pairs one after the other; m_club says whose
 */
std::vector<Ride> clubRides()
{
    std::vector<std::pair<int, FleetE>> pairs;
    for ( int b = 0; b < biomeCount(); ++b )
    {
        const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
        if ( !place.m_country || packsAt( place ) <= 0.0f ) continue;
        const FleetE fleet = countryInfo( place.m_country ).m_fleet;
        for ( int club : clubsAt( place ) )
            if ( std::find( pairs.begin(), pairs.end(), std::pair{ club, fleet } ) == pairs.end() )
                pairs.emplace_back( club, fleet );
    }
    // (The testing switches bring any club anywhere: those without a place of their own ride as in North America.)
    for ( int club = 0; club < static_cast<int>( clubs().size() ); ++club )
        if ( std::none_of( pairs.begin(), pairs.end(), [club]( const auto &p ) { return p.first == club; } ) )
            pairs.emplace_back( club, FleetE::NORTH_AMERICA );
    std::vector<Ride> out;
    for ( const auto &[club, fleet] : pairs )
        for ( int v = 0; v < ClubVariants; ++v ) out.push_back( makeClubRide( club, fleet, v ) );
    return out;
}

}   // namespace

void Models::layoutTraffic()
{
    m_late = std::make_shared<LateBuild>();
    LateBuild &late = *m_late;

    // The everyday two-wheelers stand before the everyday cars.
    m_rideFirst = m_traffic.size();
    late.m_rides = allRides();
    const std::vector<Ride> members = clubRides();
    late.m_rides.insert( late.m_rides.end(), members.begin(), members.end() );
    // Behind them the motorcycles' twins whose riders greet: built only when one of them meets the player.
    const size_t plain = late.m_rides.size();
    for ( size_t i = 0; i < plain; ++i )
    {
        Ride twin = late.m_rides[i];
        if ( twin.m_kind == TwoE::SCOOTER || twin.m_kind == TwoE::ELECTRIC ) continue;
        twin.m_greets = true;
        late.m_rides.push_back( twin );
    }
    // And the clubs' members once more, shaking a fist at whoever knocked one of them down.
    for ( size_t i = 0; i < plain; ++i )
        if ( late.m_rides[i].m_club >= 0 )
        {
            Ride twin = late.m_rides[i];
            twin.m_fist = true;
            late.m_rides.push_back( twin );
        }
    m_rideModel.assign( static_cast<size_t>( TwoE::COUNT ) * static_cast<size_t>( FleetE::COUNT ), {} );
    m_clubModel.assign( clubs().size() * static_cast<size_t>( FleetE::COUNT ), {} );
    size_t greeted = 0, shaken = 0;   // the plain rides the next twins belong to
    for ( const Ride &ride : late.m_rides )
    {
        const TwoShape &s = twoShape( ride.m_kind );
        VehicleModel    vm;
        vm.m_ridden = true;
        vm.m_twoWheeler = true;
        vm.m_length = s.m_length;
        vm.m_width = s.m_width;
        vm.m_pace = s.m_pace;
        vm.m_mass = s.m_mass;
        vm.m_tailLamp = s.m_tail;
        vm.m_turnRear = s.m_turnRear;
        vm.m_turnFront = s.m_turnFront;
        vm.m_headLamp = s.m_head;
        vm.m_rides[0] = ride.m_look[0];
        vm.m_rides[1] = ride.m_look[1];
        vm.m_shirt = ride.m_look[0].m_topColor;
        vm.m_helmet = ride.m_helmet[0];
        vm.m_pillion = ride.m_pillion;
        vm.m_shirt2 = ride.m_look[1].m_topColor;
        vm.m_helmet2 = ride.m_helmet[1];
        const int slot = static_cast<int>( m_traffic.size() );
        if ( ride.m_greets )
        {
            while ( late.m_rides[greeted].m_kind == TwoE::SCOOTER || late.m_rides[greeted].m_kind == TwoE::ELECTRIC )
                ++greeted;
            m_traffic[m_rideFirst + greeted++].m_greetModel = slot;
        }
        else if ( ride.m_fist )
        {
            while ( late.m_rides[shaken].m_club < 0 ) ++shaken;
            m_traffic[m_rideFirst + shaken++].m_fistModel = slot;
        }
        else if ( ride.m_club >= 0 )
            m_clubModel[static_cast<size_t>( ride.m_club ) * static_cast<size_t>( FleetE::COUNT ) +
                        static_cast<size_t>( ride.m_fleet )]
                .push_back( slot );
        else
            m_rideModel[static_cast<size_t>( ride.m_kind ) * static_cast<size_t>( FleetE::COUNT ) +
                        static_cast<size_t>( ride.m_fleet )]
                .push_back( slot );
        m_traffic.push_back( vm );
    }

    late.m_combos = everydayCombos( everydayData() );
    m_everydayModel.assign( static_cast<size_t>( BodyE::COUNT ),
                            std::vector<int>( everydayData().m_paints.size(), -1 ) );
    for ( const auto &[body, paint] : late.m_combos )
    {
        VehicleModel vm;
        vm.m_everyday = true;
        if ( body == BodyE::KEICAR || body == BodyE::KEIVAN ) vm.m_plateKind = PlateKindE::KEI;
        vm.m_pace = body == BodyE::FLATBED ? 0.9f : 1.0f;
        m_everydayModel[static_cast<size_t>( body )][static_cast<size_t>( paint )] = static_cast<int>( m_traffic.size() );
        m_traffic.push_back( vm );
    }

    const auto &signatures = signatureShapes();
    m_signatureModel.assign( signatures.size(), {} );
    for ( size_t s = 0; s < signatures.size(); ++s )
    {
        const SignatureShape &sig = signatures[s];
        for ( size_t p = 0; p < std::max<size_t>( 1, sig.m_paints.size() ); ++p )
        {
            VehicleModel vm;
            vm.m_signature = true;
            vm.m_truck = sig.m_truck;
            vm.m_pace = sig.m_pace;
            vm.m_twoWheeler = sig.m_twoWheeler;
            vm.m_group = sig.m_group;
            if ( sig.m_shape >= 0 )
                vm.m_plateKind = plateKindOf( dataShapes()[static_cast<size_t>( sig.m_shape )].m_name );
            late.m_sigs.emplace_back( static_cast<int>( s ), static_cast<int>( p ) );
            m_signatureModel[s].push_back( static_cast<int>( m_traffic.size() ) );
            m_traffic.push_back( vm );
        }
    }

    late.m_vehicles = m_traffic.size() - m_rideFirst;
    late.m_items.resize( late.m_vehicles + trainLines().size() );
    late.m_wanted.assign( static_cast<size_t>( biomeCount() ), 0 );
    late.m_needed.assign( static_cast<size_t>( biomeCount() ), 0 );
}

std::vector<int> Models::trafficSlots( BiomeE place ) const
{
    std::vector<int> out;
    const BiomeDef  &def = biomeDef( place );
    if ( !def.m_country ) return out;   // such a place picks nothing that is built late
    for ( const bool wide : { false, true } )   // a wide road counts as town
    {
        const DrivePlace at = drivePlace( def, place, wide );
        for ( const auto &mix : { signatureMix( at ), lorryMix( at ) } )
            for ( const SignaturePick &p : mix )
                if ( const size_t i = static_cast<size_t>( p.m_signature ); i < m_signatureModel.size() )
                    out.insert( out.end(), m_signatureModel[i].begin(), m_signatureModel[i].end() );
        // What comes only at its time: winter service, school runs, a wedding's vehicles.
        for ( const int s : timedShapes( at ) )
            if ( const size_t i = static_cast<size_t>( s ); i < m_signatureModel.size() )
                out.insert( out.end(), m_signatureModel[i].begin(), m_signatureModel[i].end() );
    }
    if ( const WeddingLine *wedding = weddingAt( drivePlace( def, place, false ).m_is ) )
    {
        const auto &signatures = signatureShapes();
        for ( size_t i = 0; i < signatures.size() && i < m_signatureModel.size(); ++i )
        {
            const std::string &name = dataShapes()[static_cast<size_t>( signatures[i].m_shape )].m_name;
            if ( name == wedding->m_lead ||
                 std::find( wedding->m_follow.begin(), wedding->m_follow.end(), name ) != wedding->m_follow.end() )
                out.insert( out.end(), m_signatureModel[i].begin(), m_signatureModel[i].end() );
        }
    }
    if ( const EverydayMix *mix = everydayMix( everydayData(), def.m_is ) )
    {
        // Every body and paint pickEveryday() can draw.
        std::vector<size_t> bodies;
        for ( size_t b = 0; b < mix->m_bodies.size(); ++b )
            if ( mix->m_bodies[b] > 0.0f ) bodies.push_back( b );
        if ( bodies.empty() ) bodies.push_back( 0 );
        std::vector<int> paints;
        for ( const auto &p : mix->m_paints ) paints.push_back( p.first );
        if ( paints.empty() ) paints.push_back( 0 );
        for ( size_t b : bodies )
            for ( int paint : paints )
                if ( b < m_everydayModel.size() && static_cast<size_t>( paint ) < m_everydayModel[b].size() &&
                     m_everydayModel[b][static_cast<size_t>( paint )] >= 0 )
                    out.push_back( m_everydayModel[b][static_cast<size_t>( paint )] );
        // Its two-wheelers, their riders of its part of the world.
        if ( mix->m_two > 0.0f )
        {
            const FleetE fleet = countryInfo( def.m_country ).m_fleet;
            const bool   any = std::any_of( mix->m_kinds.begin(), mix->m_kinds.end(), []( float w ) { return w > 0.0f; } );
            for ( size_t k = 0; k < mix->m_kinds.size(); ++k )
            {
                if ( any ? mix->m_kinds[k] <= 0.0f : k != 0 ) continue;
                const size_t at = k * static_cast<size_t>( FleetE::COUNT ) + static_cast<size_t>( fleet );
                if ( at < m_rideModel.size() ) out.insert( out.end(), m_rideModel[at].begin(), m_rideModel[at].end() );
            }
        }
    }
    std::sort( out.begin(), out.end() );
    out.erase( std::unique( out.begin(), out.end() ), out.end() );
    return out;
}

void Models::wantTraffic( BiomeE place )
{
    const size_t p = static_cast<size_t>( place );
    if ( !m_late || p >= m_late->m_wanted.size() || m_late->m_wanted[p] ) return;
    m_late->m_wanted[p] = 1;
    for ( int slot : trafficSlots( place ) ) m_late->want( static_cast<size_t>( slot ) - m_rideFirst );
}

float Models::needTraffic( BiomeE place )
{
    const size_t p = static_cast<size_t>( place );
    if ( !m_late || p >= m_late->m_needed.size() || m_late->m_needed[p] ) return 0.0f;
    wantTraffic( place );
    std::vector<size_t> missing;
    for ( int slot : trafficSlots( place ) )
    {
        const size_t i = static_cast<size_t>( slot ) - m_rideFirst;
        m_late->want( i );   // (dropped by finishLate(), if that came in between)
        if ( !m_late->m_items[i].m_ready ) missing.push_back( i );
    }
    m_late->m_needed[p] = 1;
    if ( missing.empty() ) return 0.0f;
    const auto began = std::chrono::steady_clock::now();
    m_late->wait( missing );
    for ( size_t i : missing ) uploadLate( i );
    return std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - began ).count();
}

bool Models::ready( int model ) const
{
    const size_t i = static_cast<size_t>( model ) - m_rideFirst;   // (below the first: far too large)
    return !m_late || i >= m_late->m_vehicles || m_late->m_items[i].m_ready;
}

void Models::wantModel( int model )
{
    const size_t i = static_cast<size_t>( model ) - m_rideFirst;
    if ( m_late && i < m_late->m_vehicles ) m_late->want( i );
}

void Models::needModel( int model )
{
    if ( ready( model ) ) return;
    const size_t i = static_cast<size_t>( model ) - m_rideFirst;
    m_late->want( i );
    m_late->wait( { i } );
    uploadLate( i );
}

void Models::wantTrain( int line )
{
    if ( !m_late || line < 0 || static_cast<size_t>( line ) >= trainLines().size() ) return;
    size_t first = 0;   // lines of the same train share its meshes
    while ( trainLines()[first].m_name != trainLines()[static_cast<size_t>( line )].m_name ) ++first;
    m_late->want( m_late->m_vehicles + first );
}

void Models::needTrain( int line )
{
    if ( !m_late || line < 0 || static_cast<size_t>( line ) >= trainLines().size() ) return;
    size_t first = 0;
    while ( trainLines()[first].m_name != trainLines()[static_cast<size_t>( line )].m_name ) ++first;
    const size_t i = m_late->m_vehicles + first;
    m_late->want( i );
    if ( m_late->m_items[i].m_ready ) return;
    m_late->wait( { i } );
    uploadLate( i );
}

void lateMemory( LateBuild *late, MemTally &t )
{
    if ( !late ) return;
    const std::lock_guard<std::mutex> lock( late->m_mutex );
    for ( const MeshBuilder &m : late->m_templates ) t.cpu( "late: everyday templates", m );
    for ( const LateItem &item : late->m_items )
        if ( item.m_built )
            for ( const MeshBuilder &m : item.m_built->m_meshes ) t.cpu( "late: waiting for upload", m );
}

void Models::uploadLate( size_t i )
{
    LateBuild &late = *m_late;
    LateItem  &item = late.m_items[i];
    if ( item.m_ready ) return;
    std::unique_ptr<LateBuilt> built;
    {
        const std::lock_guard<std::mutex> lock( late.m_mutex );
        built = std::move( item.m_built );
    }
    if ( !built ) return;
    item.m_ready = true;
    if ( i >= late.m_vehicles )
    {
        const size_t        train = i - late.m_vehicles;
        std::array<Mesh, 2> parts = { built->m_meshes[0].upload(), built->m_meshes[1].upload() };
        for ( size_t t = 0; t < m_trains.size(); ++t )
            if ( trainLines()[t].m_name == trainLines()[train].m_name ) m_trains[t] = parts;
        return;
    }
    VehicleModel &vm = m_traffic[m_rideFirst + i];
    vm.m_mesh = built->m_meshes[0].upload();
    vm.m_far = built->m_meshes[1].upload();
    const size_t cars = late.m_rides.size(), shapes = cars + late.m_combos.size();
    if ( i < cars || ( i >= shapes && vm.m_twoWheeler ) )
    {
        vm.m_bare = built->m_meshes[2].upload();
        vm.m_bareFar = built->m_meshes[3].upload();
    }
    if ( i < cars ) return;   // a two-wheeler knows its size from the start
    vm.m_length = built->m_length;
    vm.m_width = built->m_width;
    if ( i >= shapes && vm.m_twoWheeler )
    {
        const SignatureShape &sig = signatureShapes()[static_cast<size_t>( late.m_sigs[i - shapes].first )];
        twoWheelerOf( dataShapes()[static_cast<size_t>( sig.m_shape )], built->m_shift, vm );
    }
    vm.m_mass = crashMass( vm.m_length, vm.m_width, i >= shapes && vm.m_truck, i >= shapes && vm.m_twoWheeler );
}

void Models::pumpLate( size_t most )
{
    if ( !m_late ) return;
    while ( most > 0 )
    {
        size_t i = 0;
        {
            const std::lock_guard<std::mutex> lock( m_late->m_mutex );
            if ( m_late->m_done.empty() ) return;
            i = m_late->m_done.front();
            m_late->m_done.pop_front();
        }
        if ( m_late->m_items[i].m_ready ) continue;   // needed before its turn
        uploadLate( i );
        --most;
    }
}

void Models::nextStage()
{
    m_shapeCache.nextStage();
    if ( !m_late ) return;
    ++m_late->m_stage;
    m_late->m_sweep = 0;
    // The places at hand ask again, and so say what they still use.
    std::fill( m_late->m_wanted.begin(), m_late->m_wanted.end(), 0 );
    std::fill( m_late->m_needed.begin(), m_late->m_needed.end(), 0 );
}

void Models::dropOld( size_t most, bool shapes )
{
    if ( shapes ) m_shapeCache.freeRetired( most * 8 );
    if ( !m_late ) return;
    LateBuild &late = *m_late;
    auto       drop = []( Mesh &mesh )
    {
        if ( mesh.vaoId || mesh.vboId ) UnloadMesh( mesh );
        mesh = Mesh{};
    };
    for ( ; late.m_sweep < late.m_items.size() && most > 0; ++late.m_sweep )
    {
        LateItem &item = late.m_items[late.m_sweep];
        if ( !item.m_ready || item.m_used + 1 >= late.m_stage ) continue;
        if ( late.m_sweep < late.m_vehicles )
        {   // Its sizes and lamps stay: they come out the same when it is built again.
            VehicleModel &vm = m_traffic[m_rideFirst + late.m_sweep];
            for ( Mesh *mesh : { &vm.m_mesh, &vm.m_far, &vm.m_bare, &vm.m_bareFar } ) drop( *mesh );
        }
        else
        {
            const size_t        train = late.m_sweep - late.m_vehicles;
            std::array<Mesh, 2> parts = m_trains[train];
            for ( Mesh &mesh : parts ) drop( mesh );
            for ( size_t t = 0; t < m_trains.size(); ++t )
                if ( trainLines()[t].m_name == trainLines()[train].m_name ) m_trains[t] = parts;
        }
        item.m_ready = item.m_queued = false;
        --most;
    }
}

void Models::finishLate()
{
    if ( !m_late ) return;
    m_late->halt();
    // What was dropped may be asked for again.
    std::fill( m_late->m_wanted.begin(), m_late->m_wanted.end(), 0 );
    std::fill( m_late->m_needed.begin(), m_late->m_needed.end(), 0 );
}

}   // namespace sunstreak
