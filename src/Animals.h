/**
 * @file Animals.h
 * @brief Every animal of the game as one smooth body: the species of data/animals.txt, their poses and their coats,
 *        and the small shapes of the birds that fly.
 *
 * A species is a profile along the spine (back line, belly line and width at a row of stations from the rump to the
 * muzzle) with legs, tails, horns and fins as their own smooth pieces. The same words describe a horse, a heron and a
 * whale; data/animals.txt says which is which. Animals are built facing +z, +x their left, the ground at y = 0.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <raylib.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief What an animal does (the word after `animal KIND x y z YAW`). */
enum class AnimalPoseE : uint8_t
{
    STAND,   ///< on its feet
    GRAZE,   ///< the head down to the ground
    WALK,    ///< a stride
    RUN,     ///< stretched out
    LIE,     ///< on its belly, the legs folded
    SIT,     ///< on its haunches, the forelegs straight
    DRINK,   ///< as grazing, the forelegs a little apart
    REAR,    ///< up on its hind legs
    PERCH,   ///< settled on a branch or a post (the feet at y = 0)
    FLY,     ///< the wings out (y is the middle of the body)
    SWIM,    ///< in the water (y is the water's surface; fish and whales: the middle of the body)
    COUNT    ///< the number of them
};

/** @brief The names of the poses, in the order of AnimalPoseE. */
extern const char *const AnimalPoseNames[static_cast<size_t>( AnimalPoseE::COUNT )];

/** @brief How finely an animal is made. */
enum class AnimalDetailE : uint8_t
{
    BAKED,   ///< the mesh seen from close by; it brings the far one with it (MeshBuilder::stood())
    NEAR,    ///< the close mesh alone
    FAR      ///< from afar and for the shadow
};

/** @brief One animal. A colour with no alpha is not said. */
struct AnimalSpec
{
    std::string m_kind;                        ///< the species (data/animals.txt)
    AnimalPoseE m_pose = AnimalPoseE::STAND;   ///< what it does
    Vector3     m_pos{};                       ///< where its feet are
    float       m_yaw = 0.0f;                  ///< rad: the way it faces (headingForward())
    float       m_scale = 1.0f;                ///< its size
    float       m_backHeight = 0.0f;           ///< > 0: scaled until the back is this high (riders, harness)
    float       m_turn = 0.0f;                 ///< rad: the head turned (positive: to its left)
    Color       m_coat{ 0, 0, 0, 0 };          ///< the coat, if not the species' own
    Color       m_coat2{ 0, 0, 0, 0 };         ///< the second colour: patches, stripes, spots
    Color       m_horn{ 0, 0, 0, 0 };          ///< horns, antlers, tusks
    Color       m_statue{ 0, 0, 0, 0 };        ///< all of one material (bronze, stone, painted wood)
    Mat         m_mat{};                       ///< its material (a statue of gold)
    uint64_t    m_key = 1;                     ///< what tells this one from the next
    bool        m_herd = false;                ///< one of a herd: lighter, and a little different from the others
    int         m_budget = 0;                  ///< > 0: the most triangles of its close mesh (the fish of a shoal)
};

/**
 * @brief The species of data/animals.txt.
 * @return their names, in the file's order
 */
std::vector<std::string> animalKinds();

/**
 * @brief Whether a species is known.
 * @param[in] kind  its name
 * @return true if data/animals.txt has it
 */
bool animalKnown( const std::string &kind );

/**
 * @brief The height of a species' back at scale 1 (where a saddle lies).
 * @param[in] kind  its name
 * @return metres (0 if unknown)
 */
float animalBack( const std::string &kind );

/**
 * @brief Where along its body a species' legs hang (the pivot of the halves of animalHalf()).
 * @param[in] kind   its name
 * @param[in] front  the forelegs, else the hind legs
 * @return metres ahead of the middle, at scale 1 (0 if it has none)
 */
float animalLegZ( const std::string &kind, bool front );

/**
 * @brief The most triangles an animal's close mesh may have: baked 1200, 520 in a herd (small ones and birds 700 and
 *        300); a model of its own (NEAR) 3200, small ones 1600.
 * @param[in] spec    the animal
 * @param[in] detail  how it is drawn
 * @return the budget
 */
int animalBudget( const AnimalSpec &spec, AnimalDetailE detail = AnimalDetailE::BAKED );

/**
 * @brief How many tails a species has.
 * @param[in] kind  its name
 * @return the number of its `tail` lines
 */
int animalTails( const std::string &kind );

/**
 * @brief Whether a species lives in the water.
 * @param[in] kind  its name
 * @return true for a swimmer
 */
bool animalSwims( const std::string &kind );

/**
 * @brief How far off its body the loosest root of an animal's ears, eyes, fins and horns stands (for the tests).
 * @param[in] spec  the animal (its pose)
 * @return as a part of the body's length (0: all on the body or in it)
 */
float animalLoosest( const AnimalSpec &spec );

/**
 * @brief The words of an `animal` line after its place, direction and pose.
 * @param[in]     w     the line's words
 * @param[in]     from  the first word to read
 * @param[in,out] s     the animal
 * @param[in]     col   turns a word into a colour (false: it is none)
 * @return false if a word is none of these
 */
bool animalWords( const std::vector<std::string> &w, size_t from, AnimalSpec &s,
                  const std::function<bool( const std::string &, Color & )> &col );

/**
 * @brief Builds an animal where it stands.
 * @param[in,out] out     the triangles (appended)
 * @param[in]     spec    which and how
 * @param[in]     detail  how finely
 * @return false if the species is unknown (nothing is appended)
 */
bool buildAnimal( MeshBuilder &out, const AnimalSpec &spec, AnimalDetailE detail = AnimalDetailE::BAKED );

/**
 * @brief Half of a running animal (the dogs of Critters.h): its front with the forelegs or its rear with the hind legs,
 *        the legs tagged for the trot (MeshBuilder::tagLimb).
 * @param[in] spec     which (position and direction are not used)
 * @param[in] front    the front half, else the rear
 * @param[in] originZ  where along the whole animal the half's origin lies (its legs' place)
 * @return the half
 */
MeshBuilder animalHalf( const AnimalSpec &spec, bool front, float originZ );

/** @brief How a bird's spread wings end. */
enum class BirdWingE : uint8_t
{
    ROUND,     ///< a rounded tip
    POINTED,   ///< narrow and pointed (gulls, falcons, ducks)
    FINGERED   ///< the long feathers spread like fingers (eagles, crows, storks)
};

/** @brief Takes a quad of a flying bird: four corners and a colour. */
using BirdQuadT = std::function<void( Vector3, Vector3, Vector3, Vector3, Color )>;

/**
 * @brief A small bird: a smooth body and head, a tail fan and two arched wings that bend at the wrist as they beat
 *        (at most 32 quads).
 * @param[in] at       the middle of its body
 * @param[in] ahead    where it heads (unit)
 * @param[in] across   its left or right (unit, level)
 * @param[in] length   its body's length
 * @param[in] wing     a wing's length
 * @param[in] flap     the wings' angle above level (rad)
 * @param[in] sitting  the wings folded, the head up
 * @param[in] peck     0..1 the head dipped
 * @param[in] color    its colour
 * @param[in] quad     takes the quads
 * @param[in] tips     how the wings end
 */
void birdShape( Vector3 at, Vector3 ahead, Vector3 across, float length, float wing, float flap, bool sitting,
                float peck, Color color, const BirdQuadT &quad, BirdWingE tips = BirdWingE::ROUND );

/**
 * @brief A bird far up in the sky: a small body and two bent wings (6 quads).
 * @param[in] at     the middle of its body
 * @param[in] ahead  where it heads (unit)
 * @param[in] out    towards one wing's tip (unit, level)
 * @param[in] chord  how broad the wing is
 * @param[in] wing   a wing's length
 * @param[in] rise   how far the tips stand above the body
 * @param[in] color  its colour
 * @param[in] quad   takes the quads
 */
void skyBird( Vector3 at, Vector3 ahead, Vector3 out, float chord, float wing, float rise, Color color,
              const BirdQuadT &quad );

}   // namespace sunstreak
