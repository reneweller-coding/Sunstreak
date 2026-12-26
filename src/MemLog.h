/**
 * @file MemLog.h
 * @brief Where the memory goes: with the environment variable SUNSTREAK_MEMLOG naming a file, a table of the bytes by
 *        kind and of what the system counts is added to it at the first frame, every ten seconds of the game and whenever
 *        the program holds notably more than ever before.
 *
 * @author Rene Weller
 */
#pragma once

#include <cstddef>
#include <map>
#include <string>

struct Mesh;

namespace sunstreak
{

class Models;
class Renderer;
class World;
class MeshBuilder;

/** @brief Bytes by kind. */
struct MemTally
{
    /** @brief One kind. */
    struct Kind
    {
        size_t m_meshes = 0;   ///< how many meshes
        size_t m_cpu = 0;      ///< bytes in the program's memory
        size_t m_gpu = 0;      ///< bytes of vertex buffers on the card
    };
    std::map<std::string, Kind> m_kinds;   ///< by name

    /**
     * @brief Adds a model that is held in the program's memory.
     * @param[in] kind  which
     * @param[in] m     it
     */
    void cpu( const char *kind, const MeshBuilder &m );

    /**
     * @brief Adds bytes held in the program's memory.
     * @param[in] kind    which
     * @param[in] bytes   how many
     * @param[in] meshes  how many meshes they are
     */
    void bytes( const char *kind, size_t bytes, size_t meshes = 0 );

    /**
     * @brief Adds a mesh that is on the card.
     * @param[in] kind  which
     * @param[in] m     it (no vertices: nothing)
     */
    void card( const char *kind, const ::Mesh &m );
};

/**
 * @brief Adds what the plants' and street trees' models kept take.
 * @param[in,out] t  the tally
 */
void floraMemory( MemTally &t );

/**
 * @brief As floraMemory(), of the street's trees.
 * @param[in,out] t  the tally
 */
void streetTreeMemory( MemTally &t );

/** @brief What the system counts for this process (bytes; 0 where it cannot be asked). */
struct ProcessMemory
{
    size_t m_working = 0;       ///< working set
    size_t m_private = 0;       ///< private bytes
    size_t m_peakWorking = 0;   ///< the largest working set so far
};

/** @return what the system counts */
ProcessMemory processMemory();

/**
 * @brief Writes the table when it is due (does nothing without SUNSTREAK_MEMLOG).
 * @param[in] models    the models
 * @param[in] renderer  the renderer
 * @param[in] world     the chunks
 * @param[in] time      the game's time (s)
 */
void memLog( const Models &models, const Renderer &renderer, World &world, double time );

}   // namespace sunstreak
