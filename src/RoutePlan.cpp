/**
 * @file RoutePlan.cpp
 * @brief The planner: a graph over the places of the map (neighbours over land, crossings between landmasses) and
 *        shortest ways through it, in a metric bent towards what a style likes.
 * @author Rene Weller
 */
#include "RoutePlan.h"

#include "Data.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <numeric>
#include <queue>
#include <set>

namespace sunstreak
{

namespace
{

constexpr size_t Neighbours = 8;         ///< roads from a place to its nearest
constexpr double Reach = 900.0;          ///< and no further (km; the spanning tree joins the rest)
constexpr double CrossingReachKm = 1500.0;   ///< crossings so long are offered besides those the map needs
constexpr size_t Ports = 6;              ///< at most so many crossings between two landmasses
constexpr double PortSpread = 130.0;     ///< with one end at least so far from the others' (km)
constexpr double HopCost = 60.0;         ///< what a stage costs besides its way: long hops before many short ones
constexpr double SeaCost = 200.0;        ///< and a crossing besides that
constexpr double ScenicDetour = 1.6;     ///< the scenic way is at most so much longer than the direct one
constexpr double LegendDetour = 2.0;     ///< and the legendary one so much
constexpr size_t LegendStops = 6;        ///< legendary roads on one journey at most

/** @brief Towns everybody has heard of. */
constexpr const char *FamousTowns[] = {
    "PARIS",       "LONDON",     "ROME",          "VENICE",        "FLORENCE",    "BARCELONA",    "LISBON",
    "AMSTERDAM",   "BERLIN",     "MUNICH",        "HAMBURG",       "VIENNA",      "PRAGUE",       "BUDAPEST",
    "ISTANBUL",    "ATHENS",     "MOSCOW",        "STOCKHOLM",     "COPENHAGEN",  "EDINBURGH",    "DUBLIN",
    "MADRID",      "SEVILLE",    "NAPLES",        "MONACO",        "BRUGES",      "KRAKOW",       "DUBROVNIK",
    "JERUSALEM",   "CAIRO",      "MARRAKECH",     "CAPE_TOWN",     "ZANZIBAR",    "DUBAI",        "SAMARKAND",
    "KATHMANDU",   "VARANASI",   "JAIPUR",        "BANGKOK",       "HANOI",       "SINGAPORE",    "HONG_KONG",
    "BEIJING",     "SHANGHAI",   "KYOTO",         "TOKYO",         "SEOUL",       "SYDNEY",       "NEW_YORK",
    "CHICAGO",     "LAS_VEGAS",  "NEW_ORLEANS",   "SAN_FRANCISCO", "MEXICO_CITY", "HAVANA",       "CARTAGENA",
    "CUSCO",       "RIO",        "BUENOS_AIRES",  "QUEBEC",
};

/** @brief A place as the planner sees it. */
struct Node
{
    BiomeE               m_place{};           ///< which
    std::array<double, 3> m_at{};             ///< on the unit sphere
    int                  m_land = -1;         ///< its landmass, those joined by land as one
    float                m_worth = 0.0f;      ///< placeRemarkable()
    bool                 m_legend = false;    ///< a legendary road
    bool                 m_endOnly = false;   ///< a motorway: journeys start or end there, none passes through
};

/** @brief A way from a node to another. */
struct Edge
{
    int    m_to = 0;          ///< the other node
    double m_km = 0.0;        ///< on the globe
    bool   m_sea = false;     ///< between landmasses
};

/** @brief The graph. */
struct Graph
{
    std::vector<Node>              m_nodes;    ///< the places
    std::vector<std::vector<Edge>> m_edges;    ///< per node
    std::vector<int>               m_index;    ///< place number -> node (-1: off the map)
    std::vector<BiomeE>            m_choice;   ///< plannablePlaces()
};

/**
 * @brief A point on the unit sphere.
 * @param[in] g  where
 * @return it
 */
std::array<double, 3> onSphere( const GeoPoint &g )
{
    constexpr double D = 3.14159265358979323846 / 180.0;
    const double     lat = g.m_lat * D, lon = g.m_lon * D;
    return { std::cos( lat ) * std::cos( lon ), std::cos( lat ) * std::sin( lon ), std::sin( lat ) };
}

/**
 * @brief The great circle between two points of the sphere.
 * @param[in] a  one
 * @param[in] b  the other
 * @return kilometres
 */
double between( const std::array<double, 3> &a, const std::array<double, 3> &b )
{
    const double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return 2.0 * 6371.0 * std::asin( std::min( 1.0, 0.5 * std::sqrt( x * x + y * y + z * z ) ) );
}

/**
 * @brief The landmass a place lies on, as seaCrossing() reads it.
 * @param[in] place  the place
 * @return its island, or its country's landmass (empty without either)
 */
std::string massOf( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    if ( d.m_island ) return d.m_island;
    if ( !d.m_country ) return {};
    const char *land = countryInfo( d.m_country ).m_land;
    return land ? land : d.m_country;
}

/**
 * @brief The places data/spectacles.txt names one by one.
 * @return their numbers
 */
std::set<int> spectaclePlaces()
{
    std::set<int> out;
    for ( const std::string &line : dataLines( dataText( "spectacles.txt" ) ) )
        for ( size_t at = line.find( "place:" ); at != std::string::npos; at = line.find( "place:", at + 6 ) )
        {
            const size_t end = line.find_first_of( ",|", at );
            std::string  key = line.substr( at + 6, end == std::string::npos ? end : end - at - 6 );
            while ( !key.empty() && key.back() == ' ' ) key.pop_back();
            out.insert( biomeId( key ) );
        }
    return out;
}

/**
 * @brief A place's worth without the lists that come from the data (spectacles).
 * @param[in] place  the place
 * @return the score
 */
float ownWorth( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    float           worth = 0.0f;
    if ( d.m_park != ParkE::NONE ) worth += 3.0f;
    if ( d.m_legend ) worth += 3.0f;
    if ( d.m_peak.m_shape != PeakShapeE::NONE || d.m_summitHeight > 0 || d.m_hairpins > 0 ) worth += 2.0f;
    if ( ( d.m_terrain.m_waterLeft > 0.5f || d.m_terrain.m_waterRight > 0.5f ) && !d.m_fresh ) worth += 1.0f;
    for ( const char *town : FamousTowns )
        if ( biomeKey( place ) == town )
        {
            worth += 2.5f;
            break;
        }
    return worth;
}

/**
 * @brief Adds a way in both directions, once.
 * @param[in,out] g    the graph
 * @param[in]     a    one node
 * @param[in]     b    the other
 */
void join( Graph &g, int a, int b )
{
    if ( a == b ) return;
    for ( const Edge &e : g.m_edges[static_cast<size_t>( a )] )
        if ( e.m_to == b ) return;
    const Node  &p = g.m_nodes[static_cast<size_t>( a )], &q = g.m_nodes[static_cast<size_t>( b )];
    const double km = between( p.m_at, q.m_at );
    const bool   sea = p.m_land != q.m_land;
    g.m_edges[static_cast<size_t>( a )].push_back( { b, km, sea } );
    g.m_edges[static_cast<size_t>( b )].push_back( { a, km, sea } );
}

/** @brief Two nodes of two landmasses. */
struct Port
{
    double m_km = 0.0;   ///< between them
    int    m_a = 0;      ///< on the one
    int    m_b = 0;      ///< on the other
};

/**
 * @brief The root of a set (union and find).
 * @param[in,out] parent  the sets
 * @param[in]     i       a member
 * @return its root
 */
int root( std::vector<int> &parent, int i )
{
    while ( parent[static_cast<size_t>( i )] != i )
        i = parent[static_cast<size_t>( i )] = parent[static_cast<size_t>( parent[static_cast<size_t>( i )] )];
    return i;
}

/**
 * @brief Builds the graph from the places, their coordinates, the landmasses and the tour.
 * @return it
 */
Graph buildGraph()
{
    Graph                      g;
    const std::set<int>        spectacles = spectaclePlaces();
    std::map<std::string, int> lands;
    std::vector<int>           landParent;
    auto                       land = [&]( const std::string &name )
    {
        const auto [it, fresh] = lands.emplace( name, static_cast<int>( landParent.size() ) );
        if ( fresh ) landParent.push_back( it->second );
        return it->second;
    };
    g.m_index.assign( static_cast<size_t>( biomeCount() ), -1 );
    auto add = [&]( BiomeE b, bool endOnly )
    {
        GeoPoint at;
        if ( g.m_index[static_cast<size_t>( b )] >= 0 || !placeLocation( b, at ) ) return;
        const std::string mass = massOf( b );
        Node              n;
        n.m_place = b;
        n.m_at = onSphere( at );
        n.m_land = mass.empty() ? -1 : land( mass );
        n.m_worth = ownWorth( b ) + ( spectacles.count( static_cast<int>( b ) ) ? 2.0f : 0.0f );
        n.m_legend = biomeDef( b ).m_legend != nullptr;
        n.m_endOnly = endOnly || biomeDef( b ).m_underwater || biomeDef( b ).m_crossing != CrossingE::NONE;
        g.m_index[static_cast<size_t>( b )] = static_cast<int>( g.m_nodes.size() );
        g.m_nodes.push_back( n );
        if ( !endOnly ) g.m_choice.push_back( b );
    };
    for ( BiomeE b : worldRoute() ) add( b, false );
    for ( BiomeE b : motorways() ) add( b, true );

    for ( const std::string &line : dataLines( dataText( "landlinks.txt" ) ) )
    {
        const std::vector<std::string> p = splitLine( line, ' ' );
        if ( p.size() != 2 ) continue;
        const int a = land( p[0] ), b = land( p[1] );
        landParent[static_cast<size_t>( root( landParent, a ) )] = root( landParent, b );
    }
    const size_t n = g.m_nodes.size();
    for ( Node &node : g.m_nodes )
        if ( node.m_land >= 0 ) node.m_land = root( landParent, node.m_land );
    // A place without a country lies with its nearest neighbour.
    for ( Node &node : g.m_nodes )
    {
        if ( node.m_land >= 0 ) continue;
        double best = 1e18;
        for ( const Node &o : g.m_nodes )
            if ( o.m_land >= 0 && between( node.m_at, o.m_at ) < best )
            {
                best = between( node.m_at, o.m_at );
                node.m_land = o.m_land;
            }
    }
    g.m_edges.resize( n );

    // Over land: the nearest neighbours, and the shortest tree that holds a landmass together.
    std::map<int, std::vector<int>> onLand;
    for ( size_t i = 0; i < n; ++i ) onLand[g.m_nodes[i].m_land].push_back( static_cast<int>( i ) );
    for ( const auto &[mass, members] : onLand )
    {
        const size_t        m = members.size();
        std::vector<double> nearest( m, 1e18 );
        std::vector<size_t> from( m, 0 );
        std::vector<bool>   in( m, false );
        size_t              last = 0;
        in[0] = true;
        for ( size_t step = 1; step < m; ++step )
        {
            size_t next = 0;
            double best = 1e18;
            for ( size_t k = 0; k < m; ++k )
            {
                if ( in[k] ) continue;
                const double km = between( g.m_nodes[static_cast<size_t>( members[last] )].m_at,
                                           g.m_nodes[static_cast<size_t>( members[k] )].m_at );
                if ( km < nearest[k] )
                {
                    nearest[k] = km;
                    from[k] = last;
                }
                if ( nearest[k] < best )
                {
                    best = nearest[k];
                    next = k;
                }
            }
            in[next] = true;
            join( g, members[from[next]], members[next] );
            last = next;
        }
        std::vector<std::pair<double, int>> near;
        for ( int i : members )
        {
            near.clear();
            for ( int j : members )
                if ( j != i && !g.m_nodes[static_cast<size_t>( j )].m_endOnly )
                {
                    const double km =
                        between( g.m_nodes[static_cast<size_t>( i )].m_at, g.m_nodes[static_cast<size_t>( j )].m_at );
                    if ( km < Reach ) near.emplace_back( km, j );
                }
            const size_t take = std::min( Neighbours, near.size() );
            std::partial_sort( near.begin(), near.begin() + static_cast<long>( take ), near.end() );
            for ( size_t k = 0; k < take; ++k ) join( g, i, near[k].second );
        }
    }
    // What the tour already knows: on along the route, and where its forks lead.
    const int count = static_cast<int>( worldRoute().size() );
    for ( int pos = 0; pos < count; ++pos )
    {
        const RouteFork f = routeFork( pos );
        const int       here = g.m_index[static_cast<size_t>( routePlace( pos ) )];
        for ( int to : { f.m_main, f.m_other } )
        {
            if ( here < 0 || to < 0 || to >= MotorwayPos ) continue;
            const int there = g.m_index[static_cast<size_t>( routePlace( to ) )];
            if ( there >= 0 && g.m_nodes[static_cast<size_t>( here )].m_land ==
                                   g.m_nodes[static_cast<size_t>( there )].m_land )
                join( g, here, there );
        }
    }

    // Across the sea: the nearest places of every two landmasses.
    std::map<std::pair<int, int>, std::vector<Port>> ports;
    {
        std::map<int, std::pair<double, int>> best;
        for ( size_t i = 0; i < n; ++i )
        {
            const Node &a = g.m_nodes[i];
            if ( a.m_endOnly ) continue;
            best.clear();
            for ( size_t j = 0; j < n; ++j )
            {
                const Node &b = g.m_nodes[j];
                if ( b.m_endOnly || b.m_land <= a.m_land ) continue;
                const double km = between( a.m_at, b.m_at );
                const auto [it, fresh] = best.emplace( b.m_land, std::make_pair( km, static_cast<int>( j ) ) );
                if ( !fresh && km < it->second.first ) it->second = { km, static_cast<int>( j ) };
            }
            for ( const auto &[mass, to] : best )
                ports[{ a.m_land, mass }].push_back( { to.first, static_cast<int>( i ), to.second } );
        }
    }
    std::vector<Port> shortest;
    for ( auto &[pair, list] : ports )
    {
        std::stable_sort( list.begin(), list.end(), []( const Port &x, const Port &y ) { return x.m_km < y.m_km; } );
        shortest.push_back( list.front() );
        std::vector<Port> taken;
        for ( const Port &p : list )
        {
            if ( taken.size() >= Ports || p.m_km > CrossingReachKm ) break;
            const bool close = std::any_of(
                taken.begin(), taken.end(),
                [&]( const Port &t )
                {
                    return between( g.m_nodes[static_cast<size_t>( t.m_a )].m_at,
                                    g.m_nodes[static_cast<size_t>( p.m_a )].m_at ) < PortSpread &&
                           between( g.m_nodes[static_cast<size_t>( t.m_b )].m_at,
                                    g.m_nodes[static_cast<size_t>( p.m_b )].m_at ) < PortSpread;
                } );
            if ( close ) continue;
            taken.push_back( p );
            join( g, p.m_a, p.m_b );
        }
    }
    // And what it takes to reach every land at all.
    std::stable_sort( shortest.begin(), shortest.end(), []( const Port &x, const Port &y ) { return x.m_km < y.m_km; } );
    std::vector<int> joined( landParent.size() );
    std::iota( joined.begin(), joined.end(), 0 );
    for ( const Port &p : shortest )
    {
        const int a = root( joined, g.m_nodes[static_cast<size_t>( p.m_a )].m_land );
        const int b = root( joined, g.m_nodes[static_cast<size_t>( p.m_b )].m_land );
        if ( a == b ) continue;
        joined[static_cast<size_t>( a )] = b;
        join( g, p.m_a, p.m_b );
    }
    // The flights to the ice, as they are flown: from the Cape, from Tasmania and from the Pole back to Chile.
    static const char *const Flights[][2] = { { "CAPE_PENINSULA", "QUEEN_MAUD_LAND" },
                                              { "TASMANIA", "ROSS_ISLAND" },
                                              { "SOUTH_POLE", "TORRES_DEL_PAINE" } };
    for ( const auto &flight : Flights )
    {
        const int a = biomeId( flight[0] ), b = biomeId( flight[1] );
        const int na = a < 0 ? -1 : g.m_index[static_cast<size_t>( a )], nb = b < 0 ? -1 : g.m_index[static_cast<size_t>( b )];
        if ( na >= 0 && nb >= 0 ) join( g, na, nb );
    }
    // A motorway or another end by itself still needs a way on.
    for ( size_t i = 0; i < n; ++i )
    {
        if ( !g.m_edges[i].empty() ) continue;
        double best = 1e18;
        int    to = -1;
        for ( size_t j = 0; j < n; ++j )
            if ( j != i && !g.m_nodes[j].m_endOnly && between( g.m_nodes[i].m_at, g.m_nodes[j].m_at ) < best )
            {
                best = between( g.m_nodes[i].m_at, g.m_nodes[j].m_at );
                to = static_cast<int>( j );
            }
        if ( to >= 0 ) join( g, static_cast<int>( i ), to );
    }
    return g;
}

/**
 * @brief The graph, built on first use and again after the data were read again.
 * @return it
 */
const Graph &graph()
{
    static DataCache<Graph> cache;
    return cache.get( [] { return buildGraph(); } );
}

/**
 * @brief The cheapest way between two nodes (Dijkstra; equal costs by node number, so it is always the same way).
 * @param[in] g       the graph
 * @param[in] from    the start
 * @param[in] to      the end
 * @param[in] barred  nodes not to be passed
 * @param[in] liking  per node, what a kilometre towards it costs (1: as it is)
 * @return the nodes, both ends included (empty: no way)
 */
std::vector<int> cheapest( const Graph &g, int from, int to, const std::vector<bool> &barred,
                           const std::function<double( const Node & )> &liking )
{
    const size_t        n = g.m_nodes.size();
    std::vector<double> cost( n, 1e18 );
    std::vector<int>    before( n, -1 );
    // Antarctica is no shortcut between other continents: its places are passed only on a trip from or to one.
    const bool ice = biomeDef( g.m_nodes[static_cast<size_t>( from )].m_place ).m_piste ||
                     biomeDef( g.m_nodes[static_cast<size_t>( to )].m_place ).m_piste;
    using Open = std::pair<double, int>;
    std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
    cost[static_cast<size_t>( from )] = 0.0;
    open.push( { 0.0, from } );
    while ( !open.empty() )
    {
        const auto [c, i] = open.top();
        open.pop();
        if ( i == to ) break;
        if ( c > cost[static_cast<size_t>( i )] ) continue;
        for ( const Edge &e : g.m_edges[static_cast<size_t>( i )] )
        {
            const Node &next = g.m_nodes[static_cast<size_t>( e.m_to )];
            if ( e.m_to != to && ( next.m_endOnly || barred[static_cast<size_t>( e.m_to )] ||
                                   ( !ice && biomeDef( next.m_place ).m_piste ) ) )
                continue;
            const double k = c + ( e.m_km + HopCost ) * liking( next ) + ( e.m_sea ? SeaCost + 0.15 * e.m_km : 0.0 );
            if ( k < cost[static_cast<size_t>( e.m_to )] )
            {
                cost[static_cast<size_t>( e.m_to )] = k;
                before[static_cast<size_t>( e.m_to )] = i;
                open.push( { k, e.m_to } );
            }
        }
    }
    std::vector<int> way;
    if ( from != to && before[static_cast<size_t>( to )] < 0 ) return way;
    for ( int i = to; i >= 0; i = before[static_cast<size_t>( i )] )
    {
        way.push_back( i );
        if ( i == from ) break;
    }
    std::reverse( way.begin(), way.end() );
    return way;
}

/**
 * @brief How long a way is.
 * @param[in] g    the graph
 * @param[in] way  its nodes
 * @return kilometres
 */
double length( const Graph &g, const std::vector<int> &way )
{
    double km = 0.0;
    for ( size_t i = 1; i < way.size(); ++i )
        km += between( g.m_nodes[static_cast<size_t>( way[i - 1] )].m_at, g.m_nodes[static_cast<size_t>( way[i] )].m_at );
    return km;
}

/**
 * @brief The way by the remarkable places: they draw it to them, less where it would become too long.
 * @param[in] g       the graph
 * @param[in] from    the start
 * @param[in] to      the end
 * @param[in] direct  the direct way
 * @return the nodes
 */
std::vector<int> scenicWay( const Graph &g, int from, int to, const std::vector<int> &direct )
{
    const std::vector<bool> none( g.m_nodes.size(), false );
    const double            most = std::max( length( g, direct ) * ScenicDetour, length( g, direct ) + 100.0 );
    for ( double pull : { 0.65, 0.5, 0.38, 0.25, 0.12 } )
    {
        std::vector<int> way = cheapest(
            g, from, to, none,
            [pull]( const Node &n ) { return 1.0 - pull * std::min( 1.0, static_cast<double>( n.m_worth ) / 4.0 ); } );
        if ( !way.empty() && length( g, way ) <= most ) return way;
    }
    return direct;
}

/**
 * @brief The way by the legendary roads near the corridor, in the order they come.
 * @param[in] g       the graph
 * @param[in] from    the start
 * @param[in] to      the end
 * @param[in] direct  the direct way
 * @return the nodes
 */
std::vector<int> legendaryWay( const Graph &g, int from, int to, const std::vector<int> &direct )
{
    const Node  &a = g.m_nodes[static_cast<size_t>( from )], &b = g.m_nodes[static_cast<size_t>( to )];
    const double span = between( a.m_at, b.m_at );
    // The legends by how far they lie out of the way.
    std::vector<std::pair<double, int>> legends;
    for ( size_t i = 0; i < g.m_nodes.size(); ++i )
    {
        const Node &n = g.m_nodes[i];
        if ( !n.m_legend || n.m_endOnly || static_cast<int>( i ) == from || static_cast<int>( i ) == to ) continue;
        if ( biomeDef( n.m_place ).m_piste && !biomeDef( a.m_place ).m_piste && !biomeDef( b.m_place ).m_piste ) continue;
        const double out = between( a.m_at, n.m_at ) + between( n.m_at, b.m_at ) - span;
        legends.emplace_back( out, static_cast<int>( i ) );
    }
    std::sort( legends.begin(), legends.end() );
    std::vector<int> stops;
    for ( const auto &[out, i] : legends )
        if ( stops.size() < LegendStops && ( stops.empty() || out < span * 0.3 + 500.0 ) ) stops.push_back( i );

    const double most = std::max( length( g, direct ) * LegendDetour, length( g, direct ) + 800.0 );
    const auto   liking = []( const Node &n ) { return n.m_legend ? 0.5 : n.m_worth > 3.0f ? 0.9 : 1.0; };
    // The order that makes the shortest round of them (six at most: every order can be tried), so that the way does
    // not run back and forth.
    auto ordered = [&]( std::vector<int> order )
    {
        std::sort( order.begin(), order.end() );
        std::vector<int> best;
        double           least = 1e18;
        do
        {
            double km = 0.0;
            int    at = from;
            for ( int s : order )
            {
                km += between( g.m_nodes[static_cast<size_t>( at )].m_at, g.m_nodes[static_cast<size_t>( s )].m_at );
                at = s;
            }
            km += between( g.m_nodes[static_cast<size_t>( at )].m_at, b.m_at );
            if ( km < least ) least = km, best = order;
        } while ( std::next_permutation( order.begin(), order.end() ) );
        return best;
    };
    // Fewer stops until the legs meet without a place twice and the way is not too long (the last one always stays).
    while ( !stops.empty() )
    {
        std::vector<int> order = ordered( stops );
        order.push_back( to );
        std::vector<bool> used( g.m_nodes.size(), false );
        for ( int s : order ) used[static_cast<size_t>( s )] = true;
        std::vector<int> way{ from };
        used[static_cast<size_t>( from )] = true;
        bool whole = true;
        for ( int stop : order )
        {
            const std::vector<int> leg = cheapest( g, way.back(), stop, used, liking );
            if ( leg.empty() )
            {
                whole = false;
                break;
            }
            for ( size_t k = 1; k < leg.size(); ++k )
            {
                way.push_back( leg[k] );
                used[static_cast<size_t>( leg[k] )] = true;
            }
        }
        if ( whole && ( stops.size() == 1 || length( g, way ) <= most ) ) return way;
        stops.pop_back();   // the one furthest out of the way
    }
    return direct;
}

/**
 * @brief Cuts the needless spikes out of a way: a place there and back again that is nothing special.
 * @param[in]     g     the graph
 * @param[in,out] way   the nodes
 */
void smooth( const Graph &g, std::vector<int> &way )
{
    for ( size_t i = 1; i + 1 < way.size(); )
    {
        const Node  &p = g.m_nodes[static_cast<size_t>( way[i - 1] )], &q = g.m_nodes[static_cast<size_t>( way[i] )],
                   &r = g.m_nodes[static_cast<size_t>( way[i + 1] )];
        const double detour = between( p.m_at, q.m_at ) + between( q.m_at, r.m_at );
        if ( p.m_land == q.m_land && q.m_land == r.m_land && q.m_worth < 2.0f &&
             detour > 1.8 * between( p.m_at, r.m_at ) + 30.0 )
        {
            way.erase( way.begin() + static_cast<long>( i ) );
            if ( i > 1 ) --i;
        }
        else
            ++i;
    }
}

/**
 * @brief The state or country a place belongs to.
 * @param[in] place  the place
 * @return its name
 */
std::string smallRegion( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    return std::string( d.m_country ? d.m_country : "" ) + "/" + ( d.m_region ? d.m_region : "" );
}

/**
 * @brief Thins a way to a number of places: the most remarkable, evenly along it.
 * @param[in] g      the graph
 * @param[in] way    the nodes
 * @param[in] want   how many are to stay (2 at least)
 * @param[in] style  the style (the legendary way keeps its legends)
 * @return the nodes left
 */
std::vector<int> thin( const Graph &g, const std::vector<int> &way, size_t want, PlanStyleE style )
{
    want = std::max<size_t>( 2, want );
    if ( way.size() <= want ) return way;
    std::vector<double> km( way.size(), 0.0 );
    for ( size_t i = 1; i < way.size(); ++i )
        km[i] = km[i - 1] + between( g.m_nodes[static_cast<size_t>( way[i - 1] )].m_at,
                                     g.m_nodes[static_cast<size_t>( way[i] )].m_at );
    const double     spacing = std::max( 1.0, km.back() / static_cast<double>( want - 1 ) );
    std::vector<int> out{ way.front() };
    size_t           last = 0;
    for ( size_t k = 1; k + 1 < want; ++k )
    {
        const double target = spacing * static_cast<double>( k );
        const size_t end = way.size() - ( want - 1 - k );   // room for those still to come
        size_t       best = last + 1;
        double       bestScore = -1e18;
        for ( size_t i = last + 1; i < end; ++i )
        {
            const Node  &n = g.m_nodes[static_cast<size_t>( way[i] )];
            const double off = std::abs( km[i] - target ) / spacing;
            double       score = static_cast<double>( n.m_worth ) - 8.0 * off * off;
            if ( style == PlanStyleE::LEGENDARY && n.m_legend ) score += 6.0;
            const std::string region = smallRegion( n.m_place );
            if ( region == smallRegion( g.m_nodes[static_cast<size_t>( out.back() )].m_place ) ) score -= 5.0;
            if ( k + 2 == want && region == smallRegion( g.m_nodes[static_cast<size_t>( way.back() )].m_place ) )
                score -= 5.0;
            if ( score > bestScore )
            {
                bestScore = score;
                best = i;
            }
        }
        out.push_back( way[best] );
        last = best;
    }
    out.push_back( way.back() );
    return out;
}

}   // namespace

RoutePlan planRoute( BiomeE from, BiomeE to, PlanStyleE style, int stages )
{
    RoutePlan    plan;
    const Graph &g = graph();
    auto         node = [&]( BiomeE b )
    {
        const size_t i = static_cast<size_t>( b );
        return i < g.m_index.size() ? g.m_index[i] : -1;
    };
    const int a = node( from ), b = node( to );
    if ( a < 0 || b < 0 ) return plan;
    const std::vector<bool> none( g.m_nodes.size(), false );
    std::vector<int>        way = cheapest( g, a, b, none, []( const Node & ) { return 1.0; } );
    if ( way.empty() ) way = { a, b };
    if ( style == PlanStyleE::SCENIC && a != b ) way = scenicWay( g, a, b, way );
    if ( style == PlanStyleE::LEGENDARY && a != b ) way = legendaryWay( g, a, b, way );
    smooth( g, way );
    if ( stages > 0 ) way = thin( g, way, static_cast<size_t>( stages ), style );

    std::set<std::string> countries;
    for ( size_t i = 0; i < way.size(); ++i )
    {
        const BiomeE    place = g.m_nodes[static_cast<size_t>( way[i] )].m_place;
        const BiomeDef &d = biomeDef( place );
        plan.m_places.push_back( place );
        if ( const char *c = shownCountry( d ) ) countries.insert( c );
        plan.m_legends += d.m_legend != nullptr;
        plan.m_parks += d.m_park != ParkE::NONE;
        if ( i > 0 ) plan.m_seas += seaCrossing( plan.m_places[i - 1], place ) >= 0;
    }
    plan.m_countries = static_cast<int>( countries.size() );
    plan.m_km = length( g, way );
    return plan;
}

std::vector<BiomeE> planStages( const RoutePlan &plan )
{
    std::vector<BiomeE> out;
    for ( size_t i = 0; i < plan.m_places.size(); ++i )
    {
        if ( i > 0 )
            if ( const int sea = seaCrossing( plan.m_places[i - 1], plan.m_places[i] ); sea >= 0 )
                out.push_back( static_cast<BiomeE>( sea ) );
        out.push_back( plan.m_places[i] );
    }
    return out;
}

double placeDistance( BiomeE a, BiomeE b )
{
    GeoPoint p, q;
    if ( !placeLocation( a, p ) || !placeLocation( b, q ) ) return 0.0;
    return between( onSphere( p ), onSphere( q ) );
}

float placeRemarkable( BiomeE place )
{
    const Graph &g = graph();
    const size_t i = static_cast<size_t>( place );
    return i < g.m_index.size() && g.m_index[i] >= 0 ? g.m_nodes[static_cast<size_t>( g.m_index[i] )].m_worth
                                                      : ownWorth( place );
}

const std::vector<BiomeE> &plannablePlaces()
{
    return graph().m_choice;
}

}   // namespace sunstreak
