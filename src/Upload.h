/**
 * @file Upload.h
 * @brief The order in which a chunk's vertex data goes to the GPU, a few slices a frame. Copying a whole chunk at once
 *        (some 4 MB) made one frame in many visibly long.
 *
 * @author Rene Weller
 */
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace sunstreak
{

/** @brief Bytes of chunk data copied to the GPU in one frame. */
constexpr size_t UploadBudget = 1024 * 1024;

/** @brief Where an upload stands in a list of streams (one vertex buffer each). */
class UploadCursor
{
public:
    /**
     * @brief Hands out the next slices, in order, until the budget is spent or everything went.
     * @param[in] sizes   the bytes of each stream
     * @param[in] budget  bytes at most
     * @param[in] copy    called as copy( stream, offset, bytes ) for every slice
     * @return true when every stream has gone whole
     */
    template <typename CopyT> bool advance( const std::vector<size_t> &sizes, size_t budget, CopyT &&copy )
    {
        while ( m_stream < sizes.size() )
        {
            if ( m_offset >= sizes[m_stream] )
            {
                ++m_stream;
                m_offset = 0;
                continue;
            }
            if ( budget == 0 ) return false;
            const size_t bytes = std::min( budget, sizes[m_stream] - m_offset );
            copy( m_stream, m_offset, bytes );
            m_offset += bytes;
            budget -= bytes;
        }
        return true;
    }

private:
    size_t m_stream = 0;   ///< the stream being copied
    size_t m_offset = 0;   ///< bytes of it already gone
};

}   // namespace sunstreak
