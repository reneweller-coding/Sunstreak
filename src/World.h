/**
 * @file World.h
 * @brief The scenery around the road, baked in 80 m chunks as the car approaches and dropped behind it.
 *
 * A chunk holds two meshes -- road and land, and the props -- in coordinates relative to the chunk's first
 * segment, so they stay precise however far the run goes. Solid props near the road become colliders.
 *
 * After the first chunks of a track a worker thread bakes the triangles on its own copy of the track (the generator
 * is deterministic, so the copy yields the same road); the main thread only uploads what is finished.
 *
 * @author Rene Weller
 */
#pragma once

#include "Customs.h"
#include "Games.h"
#include "Models.h"
#include "Season.h"
#include "Track.h"
#include "Upload.h"

#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace sunstreak
{

constexpr int    ChunkSegments = 16;                            ///< segments per chunk
constexpr double ChunkLength = ChunkSegments * SegmentLength;   ///< metres per chunk
constexpr double ViewDistance = 1150.0;                         ///< how far ahead chunks exist
constexpr double KeepBehind = 320.0;                            ///< how far behind chunks stay (looking back)
constexpr double LodDistance = 320.0;                           ///< chunks further ahead show their scenery from afar
constexpr float  LodLateral = 130.0f;                           ///< scenery further from the road is always far

/** @brief Something solid beside the road. */
struct Collider
{
    double m_s = 0;        ///< distance along the road
    float  m_x = 0;        ///< lateral offset
    float  m_radius = 0;   ///< size
    bool   m_glance = false;   ///< met from the side, it turns the car away like a rail instead of crashing it
    bool   m_soft = false;     ///< driven straight into, it gives way and only slows the car (a hedge, a garden fence)
};

/** @brief A moving part of a prop that stands in the chunk (the renderer draws it, near, with its own matrix). */
struct Mover
{
    Vector3   m_pos{};                         ///< where the prop's origin stands, relative to the chunk's origin
    float     m_yaw = 0.0f;                    ///< the way the prop faces
    float     m_scale = 1.0f;                  ///< its size
    float     m_phase = 0.0f;                  ///< where in its movement it starts, 0..1 (neighbours differ)
    PropKindE m_kind = PropKindE::LANDMARK;    ///< which prop
    uint32_t  m_variant = 0;                   ///< which variant of it (Models::variantIndex())
    uint32_t  m_part = 0;                      ///< which of its parts
    bool      m_keyed = false;                 ///< m_keys paint it (the prop has key colours)
    Color     m_keys[3] = {};                  ///< the key colours A, B, C the prop was painted with
};

/** @brief What a walkway is. */
enum class WalkwayE : uint8_t
{
    VERGE,          ///< the shoulder of a country road, beyond the edge line
    PAVEMENT,       ///< a town's pavement beside the parking lane
    CROSS_STREET,   ///< where a cross street meets a town's street: the way on across it
};

constexpr uint8_t WalkShop = 1;   ///< Walkway::m_flags: a shop front stands behind it

/** @brief Where people may walk beside one segment of the road: two points, a width, what lies behind it. */
struct Walkway
{
    long      m_seg = 0;                    ///< the segment (it covers its 5 m)
    int8_t    m_side = 1;                   ///< -1 left, 1 right
    WalkwayE  m_kind = WalkwayE::VERGE;     ///< what it is
    uint8_t   m_flags = 0;                  ///< WalkShop
    uint8_t   m_busy = 0;                   ///< 0..255 how busy it is (a town: its traffic; a verge: how much people walk there)
    float     m_x0 = 0.0f;                  ///< the lateral offset of its inner edge at the segment's start (signed)
    float     m_x1 = 0.0f;                  ///< and at its end
    float     m_width = 0.0f;               ///< metres, outwards from the inner edge
    float     m_lift0 = 0.0f;               ///< its height over the road's plane at the inner edge's offset, at the start
    float     m_lift1 = 0.0f;               ///< and at the end
};

/** @brief A zebra crossing over the road, with a pavement on either side. */
struct Zebra
{
    double m_s = 0.0;      ///< its middle along the road
    float  m_edge = 0.0f;  ///< the lateral offset of the kerbs (the road lies between -m_edge and m_edge)
};

/** @brief A free dog of a village, lying or standing beyond the shoulder (Critters.h makes it get up and run along). */
struct DogSpot
{
    double  m_s = 0.0;       ///< along the road
    float   m_x = 0.0f;      ///< lateral offset (signed)
    float   m_lift = 0.0f;   ///< its height over the road's plane there
    float   m_yaw = 0.0f;    ///< the way it faces against the road (rad, positive right)
    float   m_edge = 0.0f;   ///< the lateral offset of the shoulder's outer edge there (unsigned): it never comes inside
    uint8_t m_coat = 0;      ///< which coat (lifeDogCoat)
    bool    m_lying = false; ///< lying down
};

/** @brief One baked piece of the world. */
struct Chunk
{
    long                  m_index = 0;      ///< chunk number (first segment / ChunkSegments)
    Vec3d                 m_origin;         ///< world position of the first segment's centre
    Bounds                m_bounds;         ///< round all of its meshes, relative to the origin (what is out of view is not drawn)
    Mesh                  m_ground{};       ///< road and land
    Mesh                  m_props{};        ///< everything standing that belongs to the road (signs, gantries, bridges)
    Mesh                  m_scenery{};      ///< the scattered props: trees, rocks, houses, towers
    Mesh                  m_sceneryFar{};   ///< the same as seen from afar (LOD)
    Mesh                  m_glass{};        ///< see-through panes (undersea tunnels), drawn after everything solid
    Mesh                  m_decals{};       ///< soft dark patches on the ground under what stands on it (up close only)
    Mesh                  m_life{};         ///< the people of the street and village scenes (drawn when the street is busy)
    Mesh                  m_lifeFair{};     ///< those who are out in fair weather only (lifeFairWeather())
    Mesh                  m_tide{};         ///< the tide's water, drawn as high as it stands (Tide.h)
    int                   m_tideStage = -1; ///< the stage it belongs to (-1: none)
    std::vector<Vector3>  m_chimneys;       ///< where the village houses' smoke rises (relative to the origin)
    std::vector<Mover>    m_movers;         ///< the moving parts of the props near the road
    std::vector<Collider> m_colliders;      ///< solid props near the road
    std::vector<Walkway>  m_walkways;       ///< where people may walk (the pedestrians read them)
    std::vector<Zebra>    m_zebras;         ///< the zebra crossings
    std::vector<DogSpot>  m_dogs;           ///< the free dogs of its villages
    std::vector<PlayPatch> m_games;         ///< the patches where games are played (Games.h)
};

/** @brief Something that really stands beside a track of snow (the tests count how empty the way is). */
struct Standing
{
    double   m_s = 0.0;       ///< along the road
    float    m_out = 0.0f;    ///< metres from the shoulder's outer edge to its origin
    float    m_high = 0.0f;   ///< how high it is
    int      m_side = 1;      ///< -1 left, 1 right
    long     m_what = -1;     ///< which landmark (Models), or -1 for a small thing of the track itself
};

/** @brief A chunk's triangles before they reach the GPU. */
struct BakedChunk
{
    long                  m_index = 0;    ///< chunk number
    Vec3d                 m_origin;       ///< world position of the first segment's centre
    MeshBuilder           m_ground;       ///< road and land
    MeshBuilder           m_props;        ///< everything standing that belongs to the road
    MeshBuilder           m_scenery;      ///< the scattered props
    MeshBuilder           m_sceneryFar;   ///< the same from afar
    MeshBuilder           m_glass;        ///< see-through panes
    MeshBuilder           m_decals;       ///< soft dark patches on the ground
    MeshBuilder           m_life;         ///< the people of the street and village scenes
    MeshBuilder           m_lifeFair;     ///< those who are out in fair weather only
    MeshBuilder           m_tide;         ///< the tide's water
    int                   m_tideStage = -1;   ///< the stage it belongs to (-1: none)
    std::vector<Vector3>  m_chimneys;     ///< where the village houses' smoke rises
    std::vector<Mover>    m_movers;       ///< the moving parts of the props near the road
    std::vector<Collider> m_colliders;    ///< solid props near the road
    std::vector<Walkway>  m_walkways;     ///< where people may walk
    std::vector<Zebra>    m_zebras;       ///< the zebra crossings
    std::vector<DogSpot>  m_dogs;         ///< the free dogs of its villages
    std::vector<PlayPatch> m_games;       ///< the patches where games are played
    std::vector<Standing>  m_standing;    ///< what stands beside a track of snow
    Bounds                m_bounds;         ///< round all of its meshes, relative to the origin
    float                 m_ms = 0.0f;    ///< how long the baking took
};

/**
 * @brief Whether a chunk is near enough to show its scenery up close.
 * @param[in] c  the chunk
 * @param[in] s  where the car is along the road
 * @return true up close, false from afar
 */
inline bool upClose( const Chunk &c, double s )
{
    return static_cast<double>( c.m_index ) * ChunkLength < s + LodDistance;
}

/**
 * @brief Sets the box round all of a baked chunk's meshes.
 * @param[in,out] c  the chunk
 */
void boundChunk( BakedChunk &c );

/**
 * @brief Where one of a stage's landmarks stands (a prop rule with PropRule::m_perStage).
 * @param[in]  seed   the track's seed
 * @param[in]  rule   the rule's index in its biome
 * @param[in]  k      which of the rule's spots
 * @param[in]  of     how many spots the rule has (PropRule::m_perStage)
 * @param[in]  stage     the stage
 * @param[in]  segments  how many segments the stage has
 * @param[out] right     whether it stands on the right (before the water decides)
 * @return the segment within the stage
 */
long landmarkSpot( uint64_t seed, size_t rule, int k, int of, long stage, long segments, bool &right );

/**
 * @brief Where a prop rule's spot lies in a stage: landmarkSpot(), or for a "goal" the finale before the stage's end (and
 *        before the quay where a crossing takes the end).
 * @param[in]  track  the track
 * @param[in]  pr     the rule
 * @param[in]  rule   its index in its biome
 * @param[in]  k      which of the rule's spots
 * @param[in]  stage  the stage
 * @param[in]  seed   the track's seed
 * @param[out] right  whether it stands on the right (before the water decides)
 * @return the segment within the stage
 */
long propSpot( const Track &track, const PropRule &pr, size_t rule, int k, long stage, uint64_t seed, bool &right );

/**
 * @brief Whether a segment lies in a village: one stretch of 250 to 550 m in roughly every other 800 m of the country.
 * @param[in] seed  the track's seed
 * @param[in] j     the segment
 * @return true in a village
 */
bool inVillage( uint64_t seed, long j );

/** @brief The chunks around the car. */
class World
{
public:
    World() = default;
    World( const World & ) = delete;
    World &operator=( const World & ) = delete;

    /** @brief Stops the worker. */
    ~World();

    /**
     * @brief Connects the world to the models.
     * @param[in] models  the prop prototypes (must outlive the world)
     */
    void init( const Models *models ) { m_models = models; }

    /**
     * @brief Adds what the chunks take to a tally (MemLog.h).
     * @param[in,out] t  the tally
     */
    void memory( struct MemTally &t );

    /** @brief Drops every chunk and lets the worker forget its track (call before a new track). */
    void clear();

    /**
     * @brief How many chunks the worker has baked: with passed(), to know that it has let go of what it was reading.
     * @return the count
     */
    uint64_t rounds()
    {
        const std::lock_guard<std::mutex> lock( m_mutex );
        return m_rounds;
    }

    /**
     * @brief Whether the chunk that was being baked at some moment is done.
     * @param[in] round  rounds() at that moment
     * @return true if nothing the worker held then is still in use
     */
    bool passed( uint64_t round )
    {
        const std::lock_guard<std::mutex> lock( m_mutex );
        return !m_busy || m_rounds > round;
    }

    /**
     * @brief Builds chunks ahead and drops those behind. The first call after clear() bakes everything wanted at once
     *        (up to maxBuilds); later calls hand the baking to the worker and copy what it finished to the GPU, at most
     *        UploadBudget bytes a call (a chunk the car is about to reach goes at once).
     * @param[in,out] track      the track (generated further when needed)
     * @param[in]     s          the camera's distance along the road
     * @param[in]     maxBuilds  chunks to finish at most this call
     * @param[in]     lead       two players: s is the car behind and this the one in front (below s: none)
     */
    void update( Track &track, double s, int maxBuilds, double lead = -1.0 );

    /**
     * @brief How far behind a point chunks are kept and drawn: in a pass in hairpins the legs below lie beside the road,
     *        so they stay (up to 1.5 km back) while it lasts and a little after.
     * @param[in] track  the track
     * @param[in] s      the distance along the road
     * @return metres behind
     */
    static double keptBehind( const Track &track, double s );

    /**
     * @brief The chunks held, nearest first.
     * @return the chunks
     */
    const std::deque<Chunk> &chunks() const { return m_chunks; }

    float  m_buildMs = 0.0f;       ///< milliseconds the main thread spent on chunks in the last update
    float  m_buildPeakMs = 0.0f;   ///< the slowest update lately (decays)
    float  m_buildMaxMs = 0.0f;    ///< the slowest single chunk
    double m_buildTotalMs = 0.0;   ///< all chunk builds together (worker time)
    int    m_buildCount = 0;       ///< chunks built
    int    m_syncBuilds = 0;       ///< chunks the main thread had to bake itself (the worker fell behind)

    /**
     * @brief The colliders near a distance.
     * @param[in]  s      the distance
     * @param[in]  range  metres before and after
     * @param[out] out    pointers to the colliders found (appended)
     */
    void collidersNear( double s, double range, std::vector<const Collider *> &out ) const;

    /**
     * @brief The terrain height beside the road, relative to the road's edge.
     * @param[in] track    the track
     * @param[in] index    the segment
     * @param[in] lateral  signed metres from the centre line
     * @param[in] terrain  the land's parameters there
     * @param[in] edge     the distance from the centre to the shoulder's outer edge
     * @return metres above the road's height at that segment
     */
    static float terrainHeight( const Track &track, long index, float lateral, const Terrain &terrain, float edge );

    /**
     * @brief The same without the canyon or the rock walls of the place (Relief.h): the ordinary land.
     * @param[in] track    the track
     * @param[in] index    the segment
     * @param[in] lateral  signed metres from the centre line
     * @param[in] terrain  the land's parameters there
     * @param[in] edge     the distance from the centre to the shoulder's outer edge
     * @return metres above the road's height at that segment
     */
    static float plainHeight( const Track &track, long index, float lateral, const Terrain &terrain, float edge );

    /**
     * @brief Bakes one chunk without the GPU, for the tests (their triangle counts).
     * @param[in,out] track  the track
     * @param[in,out] c      the chunk (m_index set by the caller)
     */
    void bake( Track &track, BakedChunk &c ) const { buildChunk( track, c ); }

    /**
     * @brief Bakes one chunk (thread-safe: reads only the models and the given track).
     * @param[in,out] track  the track (generated further when needed)
     * @param[in,out] c      the chunk (m_index set by the caller)
     */
    void buildChunk( Track &track, BakedChunk &c ) const;

    SeasonClock
        m_seasons;   ///< how the seasons run (set while the worker stands still: before building, after clear())
    Calendar m_calendar;   ///< what stands only at its time (set as m_seasons is)

private:
    /** @brief A baked chunk on its way to the GPU: shown only when it is all there. */
    struct Pending
    {
        BakedChunk          m_baked;    ///< the triangles
        Chunk               m_chunk;    ///< the chunk with its buffers, still being filled
        std::vector<size_t> m_sizes;    ///< bytes of every buffer of every mesh
        UploadCursor        m_cursor;   ///< how far the copying is
    };

    /**
     * @brief Bakes the chunks of a new track and sends them to the card, on several threads.
     * @param[in,out] track  the track
     * @param[in]     from   the first chunk
     * @param[in]     to     behind the last
     */
    void bakeAhead( Track &track, long from, long to );

    /**
     * @brief Makes the buffers of a baked chunk; finishUpload() fills them.
     * @param[in,out] baked  the triangles (moved from)
     */
    void startUpload( BakedChunk &&baked );

    /**
     * @brief Copies more of the chunk on its way; appends it once it is whole.
     * @param[in,out] budget  bytes that may still go in this call (reduced by what went)
     * @return true when the chunk was appended
     */
    bool finishUpload( size_t &budget );

    /** @brief The worker: bakes the requested chunks on its own track. */
    void work();

    const Models     *m_models = nullptr;   ///< prop prototypes
    std::deque<Chunk> m_chunks;             ///< ordered by index
    std::unique_ptr<Pending> m_pending;     ///< the chunk on its way to the GPU (the next one after m_chunks)

    std::thread                m_thread;           ///< the worker
    std::mutex                 m_mutex;            ///< guards everything below
    std::condition_variable    m_wake;             ///< jobs arrived, or quit
    std::condition_variable    m_idle;             ///< the worker finished a chunk
    std::deque<long>           m_jobs;             ///< chunks to bake
    std::deque<BakedChunk>     m_done;             ///< baked, waiting for the upload
    std::unique_ptr<Track>     m_workerTrack;      ///< the worker's copy of the track (none: bake on the main thread)
    bool                       m_busy = false;     ///< the worker is baking
    bool                       m_quit = false;     ///< the worker should end
    uint64_t                   m_generation = 0;   ///< bumped by clear(): older results are dropped
    uint64_t                   m_rounds = 0;       ///< how many chunks the worker has baked
    long                       m_requested = -1;   ///< the last chunk asked for
    std::map<long, BakedChunk> m_ready;            ///< baked chunks that arrived before their predecessors
};

}   // namespace sunstreak
