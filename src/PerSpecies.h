/**
 * @file PerSpecies.h
 * @brief Models of the plants, built species by species when first asked for: a drive sees only a few of them.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace sunstreak
{

/** @brief A fixed number of models per species, each species' built once. Threads may share it. */
class PerSpecies
{
public:
    /**
     * @param[in] species  how many species
     * @param[in] each     models a species
     */
    PerSpecies( size_t species, size_t each )
        : m_meshes( species * each ), m_each( each ), m_species( species ), m_once( new std::once_flag[species] ),
          m_done( new std::atomic<bool>[species] )
    {
        for ( size_t s = 0; s < species; ++s ) m_done[s].store( false );
    }

    /**
     * @brief A species' models, built now if this is the first time.
     * @param[in] species  which
     * @param[in] build    called with a pointer to its models
     * @return them
     */
    template <typename BuildT> const MeshBuilder *get( size_t species, BuildT &&build )
    {
        std::call_once( m_once[species],
                        [&]
                        {
                            build( &m_meshes[species * m_each] );
                            for ( size_t i = 0; i < m_each; ++i ) m_meshes[species * m_each + i].shrink();
                            m_done[species].store( true, std::memory_order_release );
                        } );
        return &m_meshes[species * m_each];
    }

    /**
     * @brief Calls back with every model built so far.
     * @param[in] with  called with each
     */
    template <typename WithT> void built( WithT &&with ) const
    {
        for ( size_t s = 0; s < m_species; ++s )
            if ( m_done[s].load( std::memory_order_acquire ) )
                for ( size_t i = 0; i < m_each; ++i ) with( m_meshes[s * m_each + i] );
    }

private:
    std::vector<MeshBuilder>             m_meshes;    ///< species by species
    size_t                               m_each;      ///< models a species
    size_t                               m_species;   ///< how many species
    std::unique_ptr<std::once_flag[]>    m_once;      ///< per species
    std::unique_ptr<std::atomic<bool>[]> m_done;      ///< per species: built
};

}   // namespace sunstreak
