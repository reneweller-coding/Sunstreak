/**
 * @file People.h
 * @brief What people wear: the everyday clothes and the traditional dress of every region, country and part of a
 *        country (data/people.txt), the look of one person drawn from them, and the low-poly figure built from a look.
 *
 * A look is everything the figure's mesh depends on; looks that are equal build the same mesh, so a renderer can keep
 * one mesh per look. The figure faces +z, stands on y = 0 and is 1.72 m tall at scale 1; the limbs are tagged for the
 * vertex shader (MeshBuilder::tagLimb), which swings them as the figure walks.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief What is worn on the upper body. */
enum class TopE : uint8_t
{
    NONE,         ///< nothing of its own (a full garment covers it)
    TSHIRT,       ///< short sleeves
    SHIRT,        ///< long sleeves, hip length
    JACKET,       ///< long sleeves, a little wider
    COAT,         ///< long sleeves, down to the knee
    TUNIC,        ///< long sleeves, down to the thigh (a kurta, a smock)
    SLEEVELESS,   ///< no sleeves
    PONCHO,       ///< a cape with a hole for the head
};

/** @brief What is worn on the lower body. */
enum class BottomE : uint8_t
{
    NONE,        ///< nothing of its own
    TROUSERS,    ///< long legs
    SHORTS,      ///< to the knee
    SKIRT,       ///< to the knee, flared
    MIDISKIRT,   ///< to the calf
    LONGSKIRT,   ///< to the ankle
    WRAP,        ///< a tube of cloth from the waist to the ankle (a sarong, a longyi)
    KILT,        ///< to the knee, pleated and checked
};

/** @brief A garment that covers body and legs both. */
enum class FullE : uint8_t
{
    NONE,        ///< none
    ROBE,        ///< a long robe to the ankle (a thobe, a djellaba)
    WIDEROBE,    ///< the same cut wide, with wide sleeves (a boubou, an agbada)
    KIMONO,      ///< a kimono tied with a broad sash
    MONK,        ///< a monk's robe, one shoulder bare, the head shaved
    DRESS,       ///< a dress to the knee
    LONGDRESS,   ///< a dress to the ankle
    HANBOK,      ///< a short jacket over a full skirt from the chest
    DIRNDL,      ///< a bodice, a blouse, a skirt and an apron
    SARI,        ///< a wrapped cloth with a blouse, its end over the shoulder
    SHUKA,       ///< a cloth wrapped round and tied at the shoulder
};

/** @brief What is worn on the head. */
enum class HeadE : uint8_t
{
    NONE,        ///< bare head
    CAP,         ///< a peaked cap
    HAT,         ///< a hat with a brim
    COWBOY,      ///< a cowboy hat
    BOWLER,      ///< a bowler hat
    BERET,       ///< a beret
    CONICAL,     ///< a conical hat of straw or palm
    STRAW,       ///< a wide straw hat
    TURBAN,      ///< a turban
    HEADSCARF,   ///< a cloth over the hair
    USHANKA,     ///< a fur hat with flaps
    CHULLO,      ///< a knitted hat with flaps
    FEZ,         ///< a fez
    KUFI,        ///< a skullcap
    KEFFIYEH,    ///< a head cloth with its cord
    BEANIE,      ///< a woollen cap
    FLATCAP,     ///< a flat cap
    SHAVED,      ///< a shaved head
    HARDHAT,     ///< a builder's helmet
};

/** @brief What is carried. */
enum class CarryE : uint8_t
{
    NONE,       ///< nothing
    BAG,        ///< a bag over the shoulder
    BACKPACK,   ///< a backpack
    SHOPPING,   ///< a shopping bag in one hand
    BASKET,     ///< a basket on the head
    BUNDLE,     ///< a bundle of cloth or wood on the head
    JAR,        ///< a jar on the head
    STICK,      ///< a staff in one hand
    JERRYCAN,   ///< a can in one hand
    CAMERA,     ///< a camera hung round the neck
    TOOL,       ///< a hoe over the shoulder
    PRAM,       ///< a pushchair pushed with both hands
    DOG,        ///< a dog on a lead
};

/** @brief How the hair is worn (DEFAULT: one of the plain cuts, the look's key choosing). */
enum class HairE : uint8_t
{
    DEFAULT,    ///< a plain cut
    AFRO,       ///< a round crown of tight curls
    BRAIDS,     ///< many thin braids down the back
    DREADS,     ///< locks
    CURLS,      ///< curls
    TOPKNOT,    ///< a knot on the crown
    BALD,       ///< bald, a rim of hair
    BOB,        ///< to the jaw
    STRAIGHT,   ///< long and straight
    PLAITS,     ///< two plaits to the chest
    BUN,        ///< a bun
    HELMET,     ///< under a helmet: only long hair shows, tied and hanging out at the back
};

/** @brief A man's beard. */
enum class BeardE : uint8_t
{
    NONE,        ///< shaven
    FULL,        ///< a full beard
    SHORT,       ///< a short one
    GOATEE,      ///< round the mouth and chin
    MOUSTACHE,   ///< a moustache
};

/** @brief Spectacles. */
enum class GlassesE : uint8_t
{
    NONE,         ///< none
    GLASSES,      ///< clear glasses
    SUNGLASSES,   ///< dark ones
};

/** @brief What kind of person is meant (an outfit's KIND): ORDINARY is everyday and traditional dress. */
enum class KindE : uint8_t
{
    ORDINARY,   ///< anybody
    SCHOOL,     ///< a child in school uniform
    WORKER,     ///< a road or building worker
    TOURIST,    ///< a visitor with a camera
    JOGGER,     ///< out running
    NURSE,      ///< a nurse
    MONK,       ///< a monk
    FARMER,     ///< a farmer with a tool
    OFFICE,     ///< dressed for the office
    COUNT       ///< the number of them
};

/** @brief The styles a `style` line of data/people.txt gives chances for. */
enum class StyleE : uint8_t
{
    BEARD,        ///< a full beard
    SHORTBEARD,   ///< a short one
    GOATEE,       ///< a goatee
    MOUSTACHE,    ///< a moustache
    GLASSES,      ///< glasses
    SUNGLASSES,   ///< sunglasses
    AFRO,         ///< HairE::AFRO
    BRAIDS,       ///< HairE::BRAIDS
    DREADS,       ///< HairE::DREADS
    CURLS,        ///< HairE::CURLS
    TOPKNOT,      ///< HairE::TOPKNOT
    BALD,         ///< HairE::BALD
    BOB,          ///< HairE::BOB
    STRAIGHT,     ///< HairE::STRAIGHT
    PLAITS,       ///< HairE::PLAITS
    BUN,          ///< HairE::BUN
    PARASOL,      ///< an umbrella against the sun
    COUNT         ///< the number of them
};

constexpr uint8_t ExtraApron = 1;    ///< an apron
constexpr uint8_t ExtraSash = 2;     ///< a sash round the waist
constexpr uint8_t ExtraBraces = 4;   ///< braces over the shoulders
constexpr uint8_t ExtraShawl = 8;    ///< a shawl over the shoulders
constexpr uint8_t ExtraVest = 16;    ///< a waistcoat over the shirt
constexpr uint8_t ExtraScarf = 32;   ///< a scarf round the neck

/** @brief A garment of the data file with the chance that it is worn. */
struct HeadChance
{
    HeadE m_head = HeadE::NONE;   ///< the headwear
    float m_chance = 0.0f;        ///< the chance 0..1
};

/** @brief A load with the chance that it is carried. */
struct CarryChance
{
    CarryE m_carry = CarryE::NONE;   ///< the load
    float  m_chance = 0.0f;          ///< the chance 0..1
};

/** @brief One outfit of data/people.txt. */
struct Outfit
{
    bool                     m_traditional = false;   ///< traditional dress (else everyday clothes)
    float                    m_share = 1.0f;          ///< everyday: a weight; traditional: per cent of the people
    uint8_t                  m_who = 0;               ///< 0 anyone, 1 men, 2 women
    TopE                     m_top = TopE::NONE;      ///< the upper body
    BottomE                  m_bottom = BottomE::NONE;   ///< the lower body
    FullE                    m_full = FullE::NONE;       ///< or a garment for both
    uint8_t                  m_extras = 0;               ///< Extra* bits
    std::vector<HeadChance>  m_heads;                    ///< headwear and its chances
    std::vector<CarryChance> m_carries;                  ///< loads and their chances
    std::vector<Color>       m_topColors;                ///< what the top or the full garment may be
    std::vector<Color>       m_bottomColors;             ///< the lower garment
    std::vector<Color>       m_accentColors;             ///< the sash, the apron, the trim
    std::vector<Color>       m_headColors;               ///< the headwear
    uint8_t                  m_when = 0;                 ///< 0 always, 1 in winter, 2 not in winter, 3 in rain
    KindE                    m_kind = KindE::ORDINARY;   ///< whom it dresses
};

/** @brief Where and when a person is: what decides what they wear. */
struct LookContext
{
    FleetE      m_fleet = FleetE::EUROPE;   ///< the region of the world
    const char *m_country = nullptr;        ///< the country (BiomeDef::m_country)
    const char *m_region = nullptr;         ///< the state or province (BiomeDef::m_region)
    int         m_place = -1;               ///< the place itself (PlaceIs::m_key; -1: not a certain one)
    bool        m_winter = false;           ///< cold: snow lies or falls
    bool        m_rain = false;             ///< it rains: an umbrella is up
    bool        m_rural = false;            ///< on a country road (loads are carried more often)
    bool        m_sunny = false;            ///< the sun is out (parasols)
    KindE       m_kind = KindE::ORDINARY;   ///< who is wanted (where no outfit of that kind is, anybody)
};

/** @brief A rocker's hair. */
enum class RockHairE : uint8_t
{
    BALD,       ///< none
    SHORT,      ///< cropped
    LONG,       ///< to the shoulders
    PONYTAIL,   ///< tied back
};

/** @brief A rocker's beard. */
enum class RockBeardE : uint8_t
{
    NONE,        ///< shaven
    STUBBLE,     ///< a few days' worth
    HANDLEBAR,   ///< a long moustache
    LONG,        ///< a long beard
    PLAIT,       ///< a long beard, plaited
};

/** @brief A rocker's dark glasses. */
enum class RockShadeE : uint8_t
{
    NONE,    ///< none
    ROUND,   ///< two round ones
    WRAP,    ///< wrapped round the face
};

/** @brief A rocker's upper body. */
enum class RockTopE : uint8_t
{
    TEE,        ///< a T-shirt
    CHECKED,    ///< a checked shirt
    TATTOOED,   ///< bare, tattooed arms
    LEATHER,    ///< a leather jacket
};

/** @brief What makes a rocker of a look (Rockers.h builds it); m_on is false for everybody else. */
struct RockerStyle
{
    bool       m_on = false;                  ///< a rocker
    RockHairE  m_hair = RockHairE::SHORT;     ///< the hair
    RockBeardE m_beard = RockBeardE::NONE;    ///< the beard
    RockShadeE m_shades = RockShadeE::NONE;   ///< dark glasses
    RockTopE   m_top = RockTopE::TEE;         ///< the upper body
    bool       m_bandana = false;             ///< a cloth tied round the head, in m_headColor
    bool       m_goggles = false;             ///< an open helmet with goggles (else a half shell)
    bool       m_vest = true;                 ///< a leather waistcoat, in m_accent
    bool       m_chaps = false;               ///< leather over the jeans
    uint8_t    m_bulk = 0;                    ///< 0 lean, 1 broad, 2 heavy
};

/** @brief One level cut through a figure's trunk: height, half width, half depth, how far forward its middle lies. */
struct TrunkRing
{
    float m_y;    ///< height
    float m_rx;   ///< half width
    float m_rz;   ///< half depth
    float m_z;    ///< its middle
};

constexpr size_t TrunkRings = 11;   ///< how many level cuts the trunk of a figure has

/**
 * @brief The trunk of the figure buildFigure() builds, from the hips to the neck.
 * @param[in] female  a woman's build
 * @param[in] fat     what a thick garment adds all round
 * @param[in] old     a little bent
 * @return its rings, from below
 */
std::array<TrunkRing, TrunkRings> figureTrunk( bool female, float fat, bool old );

/** @brief One person's look: everything their figure's mesh depends on. */
struct Look
{
    uint64_t m_key = 0;                      ///< equal for equal looks
    bool     m_female = false;               ///< a woman's build
    bool     m_longHair = false;             ///< long hair
    bool     m_child = false;                ///< a child: a larger head (the figure is scaled down by who places it)
    bool     m_old = false;                  ///< grey and a little bent
    TopE     m_top = TopE::NONE;             ///< the upper body
    BottomE  m_bottom = BottomE::TROUSERS;   ///< the lower body
    FullE    m_full = FullE::NONE;           ///< a garment for both
    uint8_t  m_extras = 0;                   ///< Extra* bits
    HeadE    m_head = HeadE::NONE;           ///< headwear
    CarryE   m_carry = CarryE::NONE;         ///< the load
    bool     m_umbrella = false;             ///< an umbrella is up
    Color    m_skin{};                       ///< the skin
    Color    m_hair{};                       ///< the hair
    Color    m_topColor{};                   ///< the upper body or the full garment
    Color    m_bottomColor{};                ///< the lower body
    Color    m_accent{};                     ///< the trim
    Color    m_headColor{};                  ///< the headwear
    Color    m_shoe{};                       ///< the shoes
    bool     m_traditional = false;          ///< dressed in the traditional way
    int      m_outfit = -1;                  ///< the outfit of the data (-1: none)
    HairE    m_style = HairE::DEFAULT;       ///< how the hair is worn
    BeardE   m_beard = BeardE::NONE;         ///< the beard
    GlassesE m_glasses = GlassesE::NONE;     ///< spectacles
    KindE    m_kind = KindE::ORDINARY;       ///< the kind of the outfit
    RockerStyle m_rocker;                    ///< a rocker's hair, beard and leathers
};

/**
 * @brief How particular the most particular scope of data/people.txt is that a place has.
 * @param[in] country  the place's country
 * @param[in] region   its region (may be nullptr)
 * @param[in] place    its number (PlaceIs::m_key; -1: none)
 * @return 5 the place, 4 its region, 3 its country, 2 its part of the world, 0 none
 */
int peopleRank( const char *country, const char *region, int place );

/**
 * @brief How many lines of data/people.txt were wrong (a line that does not parse, a country or a region that is none).
 * @return the number
 */
int peopleErrors();

/**
 * @brief How many outfits the data file holds.
 * @return the number
 */
int peopleOutfitCount();

/**
 * @brief How many everyday outfits a region of the world has of its own.
 * @param[in] fleet  the region
 * @return the number
 */
int peopleEveryday( FleetE fleet );

/**
 * @brief The outfit of the data by its number.
 * @param[in] index  0..peopleOutfitCount()-1
 * @return the outfit
 */
const Outfit &peopleOutfit( int index );

/**
 * @brief Picks a person's look: their sex, an outfit (traditional with the data's share, else everyday), their colours,
 *        what they wear on the head and carry. Equal seeds in equal places give equal looks, and only a few variants
 *        (the seed's lowest three bits) per outfit exist, so the meshes can be shared.
 * @param[in] ctx   where and when
 * @param[in] seed  the person's number
 * @return the look
 */
Look pickLook( const LookContext &ctx, uint64_t seed );

/**
 * @brief Picks hair style, beard and glasses by the `style` lines of the place, for the sex and age the look has
 *        (pickLook() does; call again after changing those).
 * @param[in]     ctx   where
 * @param[in]     seed  the person's number
 * @param[in,out] look  the look
 */
void pickStyle( const LookContext &ctx, uint64_t seed, Look &look );

/**
 * @brief The chance a `style` line gives for a place and sex.
 * @param[in] ctx     where
 * @param[in] female  whose
 * @param[in] style   which
 * @return 0..1
 */
float styleChance( const LookContext &ctx, bool female, StyleE style );

/**
 * @brief How many lines of a text in the form of data/people.txt do not read.
 * @param[in] text  the text
 * @return the number
 */
int peopleLineErrors( const std::string &text );

/** @brief How finely a figure is built. */
enum class FigureDetailE
{
    NEAR,    ///< up close
    BAKED,   ///< baked into the world beside the road: seen as close as what drives, so round too
    FAR,     ///< from afar
    MIDDLE,  ///< in the middle distance, and baked into the world away from the road
};

/**
 * @brief Builds a person's figure.
 * @param[in]  look  the look
 * @param[out] mesh  the triangles (appended): the figure faces +z and stands on y = 0, 1.72 m tall
 * @param[in]     detail  how finely
 */
void buildFigure( const Look &look, MeshBuilder &mesh, FigureDetailE detail = FigureDetailE::NEAR );

/**
 * @brief How far down a skirt, a robe or a dress reaches.
 * @param[in] look  the person
 * @return the hem's height in the standing figure, 0 without such a garment
 */
float figureHem( const Look &look );

}   // namespace sunstreak
