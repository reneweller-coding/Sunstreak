/**
 * @file PlateDraw.h
 * @brief Number plates as triangles: letters in the game's own strokes and in traced signs (data/plate-glyphs.txt),
 *        bands, seals and stickers; the plain form for afar; and the meshes of the cars in view.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Plates.h"

#include <array>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr int   PlateTriangles = 350;   ///< about the most a near plate takes
constexpr int   PlateFarTriangles = 14;   ///< and a far or parked one

/**
 * @brief A plate's size on a car.
 * @param[in] shape  its shape
 * @return width and height in metres, their true size
 */
Vector2 plateSize( PlateShapeE shape );

/**
 * @brief Builds a plate at the origin, facing -z (+x is the viewer's left), its back at z = +0.01.
 * @param[out] out    where the triangles go
 * @param[in]  plate  what it says
 * @param[in]  rear   the rear plate (its colour, its inspection disc)
 * @param[in]  glow   how much it lights itself
 */
void buildPlate( MeshBuilder &out, const Plate &plate, bool rear, float glow = 0.1f );

/**
 * @brief The plain form: face, bands and bars instead of letters, at most PlateFarTriangles.
 * @param[out] out    where the triangles go
 * @param[in]  style  its line
 * @param[in]  shape  its size
 * @param[in]  rear   the rear plate
 */
void buildPlateFar( MeshBuilder &out, const PlateStyle &style, PlateShapeE shape, bool rear );

/**
 * @brief The plate of a parked car at the end the driver sees, in the plain form (at most PlateFarTriangles).
 * @param[in,out] out    the scenery
 * @param[in]     where  where the car is from
 * @param[in]     seed   its number
 * @param[in]     rear   the end towards the driver is its rear
 * @param[in]     ends   where its rear and front surfaces lie at plate height (z)
 * @param[in]     spot   where the car stands
 * @param[in]     yaw    the way it faces
 */
void addParkedPlate( MeshBuilder &out, const PlateContext &where, uint64_t seed, bool rear, Vector2 ends, Vector3 spot,
                     float yaw );

/**
 * @brief Whether every sign of a text can be drawn (the game's strokes or a traced glyph).
 * @param[in] text  UTF-8
 * @return true if nothing is missing
 */
bool plateCanWrite( const std::string &text );

/**
 * @brief How many lines of data/plate-glyphs.txt were wrong.
 * @return the number
 */
int plateGlyphErrors();

/** @brief The plate meshes of the vehicles in view: built on demand, a few a frame, let go when the car is gone. */
class PlateCache
{
public:
    /** @brief Frees the meshes. */
    ~PlateCache();

    /** @brief A new frame: what was not asked for in a while is let go. */
    void frame();

    /** @brief Lets everything go (before the window closes, or after the data was read again). */
    void clear();

    /**
     * @brief The mesh of one plate of a car.
     * @param[in] key    the car's own number
     * @param[in] place  where it comes from
     * @param[in] kind   what it is
     * @param[in] rear   which end
     * @param[in] near   with letters (else the plain form)
     * @param[in] year   the computer's year
     * @return the mesh, or nullptr if it has no plate at this end
     */
    const Mesh *mesh( uint64_t key, BiomeE place, PlateKindE kind, bool rear, bool near, int year );

private:
    /** @brief One plate of one car. */
    struct Entry
    {
        uint64_t m_key = 0;      ///< the car and the end (0: free)
        uint32_t m_used = 0;     ///< the frame it was last asked for
        Plate    m_plate;        ///< what it says
        Mesh     m_near{};       ///< with letters (none: not built yet)
    };

    /**
     * @brief Frees an entry.
     * @param[in,out] e  the entry
     */
    static void release( Entry &e );

    static constexpr size_t Slots = 128;    ///< plates held at most
    static constexpr int    PerFrame = 2;   ///< near meshes built in one frame at most

    std::array<Entry, Slots> m_slots;        ///< the cars' plates
    std::vector<Mesh>        m_far;          ///< the plain forms, per line, shape and end
    uint32_t                 m_frame = 1;    ///< counts the frames
    int                      m_built = 0;    ///< near meshes built in this one
    int                      m_generation = -1;   ///< the data they were built from
};

}   // namespace sunstreak
