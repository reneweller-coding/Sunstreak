/**
 * @file MemLog.cpp
 * @brief The table of where the memory goes (MemLog.h).
 *
 * @author Rene Weller
 */
#include "MemLog.h"

#include "Data.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "Renderer.h"
#include "World.h"

#include <cstdio>
#include <cstdlib>
#include <set>

namespace sunstreak
{

namespace
{

constexpr size_t GpuVertex = 36;   ///< bytes of a vertex on the card (MeshBuilder's five streams)

}   // namespace

void MemTally::cpu( const char *kind, const MeshBuilder &m )
{
    Kind &k = m_kinds[kind];
    k.m_meshes += m.triangleCount() ? 1 : 0;
    k.m_cpu += m.bytes();
}

void MemTally::bytes( const char *kind, size_t bytes, size_t meshes )
{
    Kind &k = m_kinds[kind];
    k.m_meshes += meshes;
    k.m_cpu += bytes;
}

void MemTally::card( const char *kind, const ::Mesh &m )
{
    if ( m.vertexCount <= 0 ) return;
    Kind &k = m_kinds[kind];
    ++k.m_meshes;
    k.m_gpu += static_cast<size_t>( m.vertexCount ) * GpuVertex + ( m.indices ? static_cast<size_t>( m.triangleCount ) * 6 : 0 );
}

void Models::memory( MemTally &t ) const
{
    for ( size_t k = 0; k < m_props.size(); ++k )
    {
        for ( const MeshBuilder &m : m_props[k] ) t.cpu( "props near", m );
        for ( const MeshBuilder &m : m_propsFar[k] ) t.cpu( "props far", m );
        for ( const MeshBuilder &m : m_propsRound[k] ) t.cpu( "props round (trees close)", m );
        for ( const auto &v : m_parts[k] )
            for ( const PartModel &p : v )
            {
                t.cpu( "moving parts", p.m_mesh );
                t.card( "moving parts", p.m_gpu );
            }
    }
    size_t held = 0;
    const size_t shapes = shapesBuilt( held );
    t.bytes( "data shapes built on first use", held, shapes );
    for ( const auto &two : m_carShapes )
        for ( const MeshBuilder &m : two ) t.cpu( "player cars' shapes", m );
    for ( const auto &car : m_playerCars )
        for ( const auto &paint : car )
            for ( const Mesh &m : paint ) t.card( "player cars painted", m );
    std::set<const MeshBuilder *> seen;
    for ( const ParkedModel &p : m_parked )
        for ( const MeshBuilder *m : { p.m_full.get(), p.m_far.get() } )
            if ( seen.insert( m ).second ) t.cpu( "parked vehicles", *m );
    for ( const MeshBuilder &m : m_parkedBodies ) t.cpu( "parked bodies in key colours", m );
    for ( size_t i = 0; i < m_traffic.size(); ++i )
    {
        const VehicleModel &v = m_traffic[i];
        const char         *kind = v.m_animal != PropKindE::COUNT ? "traffic: animals"
                                   : v.m_police                  ? "traffic: police and swimmers"
                                   : i >= m_rideFirst && v.m_twoWheeler ? "traffic: two-wheelers"
                                   : i >= m_rideFirst            ? "traffic: built where wanted"
                                                                 : "traffic: built at start";
        t.card( kind, v.m_mesh );
        t.card( kind, v.m_far );
        t.card( kind, v.m_bare );
        t.card( kind, v.m_bareFar );
    }
    for ( const MeshBuilder &m : m_flags ) t.cpu( "flags and signs", m );
    for ( const MeshBuilder &m : m_post ) t.cpu( "flags and signs", m );
    for ( const auto &train : m_trains )
        for ( const Mesh &m : train ) t.card( "trains", m );
    for ( const Mesh &m : m_hitchhikers ) t.card( "other meshes", m );
    for ( const Mesh &m : m_sky ) t.card( "other meshes", m );
    for ( const auto &line : m_worksLine )
        for ( const Mesh &m : line ) t.card( "other meshes", m );
    lateMemory( m_late.get(), t );
}

void Renderer::memory( MemTally &t ) const
{
    for ( const auto &[key, f] : m_figures ) t.card( "people (figures)", f.m_mesh );
    for ( const auto &[key, m] : m_roamMeshes ) t.card( "roaming animals", m.m_mesh );
    for ( const auto &[key, m] : m_dogMeshes ) t.card( "other meshes", m );
    for ( const auto &[key, m] : m_workMeshes ) t.card( "field machines", m );
    for ( const auto &[key, m] : m_keyedParts ) t.card( "moving parts", m );
}

void World::memory( MemTally &t )
{
    auto baked = [&]( const BakedChunk &c )
    {
        for ( const MeshBuilder *m : { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals,
                                       &c.m_life, &c.m_lifeFair } )
            t.cpu( "chunks waiting for the card", *m );
    };
    for ( const Chunk &c : m_chunks )
        for ( const Mesh *m : { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals,
                                &c.m_life, &c.m_lifeFair } )
            t.card( "chunks", *m );
    const std::lock_guard<std::mutex> lock( m_mutex );
    for ( const BakedChunk &c : m_done ) baked( c );
    for ( const auto &[index, c] : m_ready ) baked( c );
    if ( m_pending ) baked( m_pending->m_baked );
}

void memLog( const Models &models, const Renderer &renderer, World &world, double time )
{
    static const char *const path = std::getenv( "SUNSTREAK_MEMLOG" );
    if ( !path || !*path ) return;
    static double       next = 0.0, asked = -1.0;
    static size_t       top = 0;
    if ( time - asked < 0.25 && time < next ) return;
    asked = time;
    const ProcessMemory mem = processMemory();
    const bool          peak = mem.m_working > top + ( 16u << 20 );
    if ( time < next && !peak ) return;
    if ( time >= next ) next = time + 10.0;
    top = std::max( top, mem.m_working );

    MemTally t;
    models.memory( t );
    renderer.memory( t );
    world.memory( t );
    floraMemory( t );
    streetTreeMemory( t );
    size_t text = 0;
    for ( const DataShape &d : dataShapes() ) text += d.m_lines.bytes();
    t.bytes( "data shapes' text", text );

    FILE *f = std::fopen( path, "a" );
    if ( !f ) return;
    const double mb = 1.0 / 1048576.0;
    std::fprintf( f, "== t %.1f s%s  working %.0f MB  private %.0f MB  peak %.0f MB\n", time, peak ? " (new top)" : "",
                  static_cast<double>( mem.m_working ) * mb, static_cast<double>( mem.m_private ) * mb,
                  static_cast<double>( mem.m_peakWorking ) * mb );
    size_t cpu = 0, gpu = 0;
    for ( const auto &[name, k] : t.m_kinds )
    {
        std::fprintf( f, "  %-34s %6zu  cpu %7.1f  card %7.1f\n", name.c_str(), k.m_meshes,
                      static_cast<double>( k.m_cpu ) * mb, static_cast<double>( k.m_gpu ) * mb );
        cpu += k.m_cpu;
        gpu += k.m_gpu;
    }
    std::fprintf( f, "  %-34s         cpu %7.1f  card %7.1f\n", "all of these", static_cast<double>( cpu ) * mb,
                  static_cast<double>( gpu ) * mb );
    std::fclose( f );
}

}   // namespace sunstreak
