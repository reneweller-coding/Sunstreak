/**
 * @file WorldData.cpp
 * @brief The world read from the data files: the places (the files of data/places), the countries (data/countries.txt), the
 *        route and where the places are (data/route.txt).
 *
 * A place file is a list of places, each a header "place ID | NAME | COUNTRY | SKY [| REGION]" and one builder step
 * per line (WorldBuilder.h); the steps are looked up in a table, not in a chain of ifs. Places whose ID names a
 * compiled biome (BiomeE) keep its number, so the records and track codes of earlier versions still mean the same
 * place; new places are numbered after them in the order of the files, which therefore only ever grow at the end.
 *
 * @author Rene Weller
 */
#include "Animals.h"
#include "Biome.h"

#include "Data.h"
#include "Drives.h"
#include "Where.h"
#include "Music.h"
#include "RadioPlaces.h"
#include "Peaks.h"
#include "Rng.h"
#include "WorldBuilder.h"
#include "Piste.h"

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <unordered_map>

namespace sunstreak
{

namespace
{

// The names the files use, in the order of the enums.

/** @brief BiomeE's names. */
const char *const BiomeNames[] = {
    "MEADOW",
    "FOREST",
    "DESERT",
    "SNOW",
    "COAST",
    "CITY",
    "MARSH",
    "NEON",
    "AUTUMN",
    "SAKURA",
    "JUNGLE",
    "SAVANNA",
    "VOLCANO",
    "AURORA",
    "LAVENDER",
    "TULIPS",
    "HIGHLANDS",
    "FJORD",
    "RICE",
    "SALT_FLATS",
    "MESA_SUNSET",
    "SUBURB",
    "HARBOR",
    "NEON_RAIN",
    "EXPRESSWAY",
    "MOON",
    "MARS",
    "CRYSTALS",
    "FUNGI",
    "CLOUDS",
    "ICEBERGS",
    "BAYOU",
    "WHEAT",
    "CLIFFS",
    "HALLOWEEN",
    "WINTER_VILLAGE",
    "RAINBOW",
    "ECLIPSE",
    "CONNEMARA",
    "WILD_ATLANTIC",
    "ISLE_OF_SKYE",
    "SNOWDONIA",
    "LAKE_DISTRICT",
    "COTSWOLDS",
    "LONDON",
    "BRITTANY",
    "NORMANDY",
    "PARIS",
    "CHAMPAGNE",
    "LOIRE_VALLEY",
    "FLANDERS",
    "RHINE_VALLEY",
    "BLACK_FOREST",
    "AUTOBAHN",
    "BAVARIA",
    "SWISS_ALPS",
    "LAVAUX",
    "SALZKAMMERGUT",
    "CHAMONIX",
    "DOLOMITES",
    "LAKE_COMO",
    "TUSCANY",
    "VIA_APPIA",
    "AMALFI",
    "SICILY",
    "COTE_D_AZUR",
    "CAMARGUE",
    "BASQUE_COAST",
    "RIOJA",
    "DOURO_VALLEY",
    "ALGARVE",
    "ANDALUSIA",
    "LA_MANCHA",
    "COSTA_DEL_SOL",
    "LANZAROTE",
    "CHEFCHAOUEN",
    "MARRAKECH",
    "HIGH_ATLAS",
    "SAHARA_DUNES",
    "SAHEL",
    "GOLD_COAST",
    "CONGO_BASIN",
    "RWANDA_HILLS",
    "ETHIOPIAN_HIGHLANDS",
    "DANAKIL",
    "LAKE_NAKURU",
    "SERENGETI",
    "KILIMANJARO",
    "ZANZIBAR",
    "ZAMBEZI",
    "OKAVANGO",
    "KALAHARI",
    "NAMIB",
    "SKELETON_COAST",
    "CAPE_PENINSULA",
    "CAPE_WINELANDS",
    "DRAKENSBERG",
    "BAOBAB_AVENUE",
    "SEYCHELLES",
    "SOCOTRA",
    "HAJAR_MOUNTAINS",
    "EMPTY_QUARTER",
    "DUBAI",
    "WADI_RUM",
    "DEAD_SEA",
    "GIZA",
    "NILE_VALLEY",
    "WHITE_DESERT",
    "CEDARS",
    "CAPPADOCIA",
    "LYCIAN_COAST",
    "ISTANBUL",
    "SANTORINI",
    "PELOPONNESE",
    "METEORA",
    "KOTOR",
    "DALMATIA",
    "ROSE_VALLEY",
    "DANUBE_DELTA",
    "TRANSYLVANIA",
    "PUSZTA",
    "BOHEMIA",
    "TATRA",
    "MASURIA",
    "SUNFLOWER_STEPPE",
    "CAUCASUS",
    "YAZD",
    "SAMARKAND",
    "KAZAKH_STEPPE",
    "TIAN_SHAN",
    "PAMIR_HIGHWAY",
    "KARAKORAM",
    "LADAKH",
    "RAJASTHAN",
    "AGRA",
    "MUMBAI",
    "GOA",
    "KERALA",
    "DARJEELING",
    "HIMALAYA",
    "KATHMANDU_VALLEY",
    "BHUTAN",
    "SRI_LANKA",
    "MALDIVES",
    "BAGAN",
    "NORTHERN_THAILAND",
    "ANDAMAN_COAST",
    "MEKONG",
    "ANGKOR",
    "SAPA",
    "HA_LONG_BAY",
    "HAI_VAN_PASS",
    "BORNEO",
    "SINGAPORE",
    "BALI",
    "BROMO",
    "CHOCOLATE_HILLS",
    "HONG_KONG",
    "GUILIN",
    "ZHANGJIAJIE",
    "BAMBOO_SEA",
    "TIBET",
    "ANHUI_VILLAGES",
    "SHANGHAI",
    "GREAT_WALL",
    "GOBI",
    "MONGOLIAN_STEPPE",
    "HANOK_VILLAGE",
    "JEJU",
    "MOUNT_FUJI",
    "KYOTO",
    "SHIRAKAWA_GO",
    "TOKYO",
    "FURANO",
    "DAINTREE",
    "RED_CENTRE",
    "BLUE_MOUNTAINS",
    "GREAT_OCEAN_ROAD",
    "MACKENZIE_BASIN",
    "ROTORUA",
    "FIORDLAND",
    "BORA_BORA",
    "NORTH_SHORE",
    "EASTER_ISLAND",
    "CARRETERA_AUSTRAL",
    "PATAGONIA",
    "PAMPAS",
    "MENDOZA",
    "ATACAMA",
    "ALTIPLANO",
    "TITICACA",
    "SACRED_VALLEY",
    "VOLCANO_AVENUE",
    "COCORA_VALLEY",
    "GRAN_SABANA",
    "AMAZON_RIVER",
    "PANTANAL",
    "LENCOIS",
    "RIO",
    "CLOUD_FOREST",
    "MAYAN_JUNGLE",
    "VINALES",
    "JAMAICA",
    "YUCATAN",
    "AGAVE_FIELDS",
    "MEXICAN_HIGHLANDS",
    "BAJA",
    "ROUTE_66",
    "LAS_VEGAS",
    "DEATH_VALLEY",
    "JOSHUA_TREE",
    "BIG_SUR",
    "YOSEMITE",
    "REDWOODS",
    "CASCADES",
    "YELLOWSTONE",
    "GRAND_CANYON",
    "ARCHES",
    "BADLANDS",
    "WEST_TEXAS",
    "FLORIDA_KEYS",
    "MIAMI",
    "SMOKY_MOUNTAINS",
    "NEW_YORK",
    "MAINE_COAST",
    "NEWFOUNDLAND",
    "PRAIRIES",
    "BANFF",
    "DENALI",
    "KAMCHATKA",
    "LAKE_BAIKAL",
    "SIBERIA",
    "GOLDEN_RING",
    "CURONIAN_SPIT",
    "FINNISH_LAKELAND",
    "LOFOTEN",
    "SMALAND",
    "JUTLAND",
    "RING_ROAD",
    "CAUSEWAY_COAST",
    "GLENCOE",
    "APPLECROSS",
    "STONEHENGE",
    "CORNWALL",
    "MONT_SAINT_MICHEL",
    "DUNE_OF_PILAT",
    "ALPE_D_HUEZ",
    "VERDON",
    "COL_DE_TURINI",
    "CORSICA",
    "MONACO",
    "ANDORRA",
    "AMSTERDAM",
    "LUXEMBOURG",
    "ROMANTIC_ROAD",
    "NORDSCHLEIFE",
    "BERLIN",
    "LIECHTENSTEIN",
    "FURKA_PASS",
    "GROSSGLOCKNER",
    "STELVIO",
    "VENICE",
    "CINQUE_TERRE",
    "PISA",
    "ROME",
    "SAN_MARINO",
    "VATICAN",
    "ALBEROBELLO",
    "SARDINIA",
    "MALTA",
    "SA_CALOBRA",
    "BARCELONA",
    "ALHAMBRA",
    "PICOS",
    "LISBON",
    "ESSAOUIRA",
    "SIDI_BOU_SAID",
    "TASSILI",
    "GHADAMES",
    "ADRAR",
    "MEROE",
    "LUXOR",
    "FOGO",
    "PINK_LAKE",
    "GAMBIA_RIVER",
    "FOUTA_DJALLON",
    "BIJAGOS",
    "FREETOWN",
    "LIBERIAN_COAST",
    "YAMOUSSOUKRO",
    "TIEBELE",
    "AGADEZ",
    "ZUMA_ROCK",
    "LAGOS",
    "KOUTAMMAKOU",
    "GANVIE",
    "MOUNT_CAMEROON",
    "ENNEDI",
    "DZANGA_SANGHA",
    "LOANGO",
    "CONGO_RAPIDS",
    "BIOKO",
    "PICO_CAO_GRANDE",
    "MOON_VIEWPOINT",
    "MURCHISON",
    "TANGANYIKA",
    "SUDD",
    "ERITREAN_HIGHLANDS",
    "LAKE_ASSAL",
    "LAAS_GEEL",
    "NGORONGORO",
    "BAZARUTO",
    "LAKE_MALAWI",
    "GREAT_ZIMBABWE",
    "SANI_PASS",
    "EZULWINI",
    "CHAMAREL",
    "KARTHALA",
    "CHAPMANS_PEAK",
    "GARDEN_ROUTE",
    "KRUGER",
    "ETOSHA",
    "DOHA",
    "KING_FAHD",
    "KUWAIT_CITY",
    "MESOPOTAMIA",
    "NEGEV",
    "BETHLEHEM",
    "PALMYRA",
    "CYPRUS",
    "PAMUKKALE",
    "ATHENS",
    "ARARAT",
    "CASPIAN",
    "DARVAZA",
    "BAND_E_AMIR",
    "ALBANIAN_RIVIERA",
    "LAKE_OHRID",
    "KOSOVO",
    "MOSTAR",
    "LAKE_BLED",
    "IRON_GATES",
    "ORHEI",
    "TRANSFAGARASAN",
    "SPIS",
    "BELOVEZHSKAYA",
    "LAHEMAA",
    "GAUJA",
    "ST_PETERSBURG",
    "MOSCOW",
    "CHUYSKY",
    "ROAD_OF_BONES",
    "CHARYN",
    "SPITI",
    "MANALI",
    "PUNJAB",
    "HAMPI",
    "MEGHALAYA",
    "SUNDARBANS",
    "SIGIRIYA",
    "BANGKOK",
    "HA_GIANG",
    "KUALA_LUMPUR",
    "BRUNEI",
    "BOROBUDUR",
    "PALAWAN",
    "DILI",
    "TAROKO",
    "TIANMEN",
    "ZHANGYE",
    "GUOLIANG",
    "HUANGSHAN",
    "BEIJING",
    "HARBIN",
    "KUMGANG",
    "SEOUL",
    "HAKONE",
    "IROHAZAKA",
    "MIYAJIMA",
    "OKINAWA",
    "ROCK_ISLANDS",
    "NAN_MADOL",
    "MAJURO",
    "TARAWA",
    "NAURU",
    "PNG_HIGHLANDS",
    "MAROVO",
    "YASUR",
    "SYDNEY",
    "SURFERS_PARADISE",
    "KIMBERLEY",
    "NULLARBOR",
    "TASMANIA",
    "CROWN_RANGE",
    "CORAL_COAST",
    "FUNAFUTI",
    "LALOMANU",
    "TONGA_BLOWHOLES",
    "TORRES_DEL_PAINE",
    "PERITO_MORENO",
    "RUTA_40",
    "VALPARAISO",
    "CARACOLES",
    "BUENOS_AIRES",
    "PUNTA_DEL_ESTE",
    "CHACO",
    "YUNGAS",
    "RAINBOW_MOUNTAIN",
    "NAZCA",
    "GALAPAGOS",
    "CARTAGENA",
    "KAIETEUR",
    "SURINAME_RIVER",
    "RIO_DO_RASTRO",
    "SAO_PAULO",
    "TRANSAMAZONICA",
    "HUMAHUACA",
    "IGUAZU",
    "MARACAS_BAY",
    "GRAND_ANSE",
    "LA_SOUFRIERE",
    "BATHSHEBA",
    "PITONS",
    "BOILING_LAKE",
    "ENGLISH_HARBOUR",
    "BRIMSTONE_HILL",
    "PUNTA_CANA",
    "CITADELLE",
    "EXUMA",
    "PANAMA_CANAL",
    "OMETEPE",
    "RUTA_DE_LAS_FLORES",
    "COPAN",
    "BLUE_HOLE",
    "RIVIERA_MAYA",
    "OAXACA",
    "MEXICO_CITY",
    "COPPER_CANYON",
    "LA_FREEWAY",
    "HOLLYWOOD",
    "NAPA",
    "SAN_FRANCISCO",
    "OREGON_COAST",
    "SEATTLE",
    "GOING_TO_THE_SUN",
    "TETONS",
    "BONNEVILLE",
    "SEDONA",
    "WHITE_SANDS",
    "PIKES_PEAK",
    "MILLION_DOLLAR",
    "MOUNT_RUSHMORE",
    "CHICAGO",
    "NEW_ORLEANS",
    "TAIL_OF_THE_DRAGON",
    "BLUE_RIDGE",
    "WASHINGTON_DC",
    "HANA",
    "DALTON",
    "YUKON",
    "ICEFIELDS",
    "SEA_TO_SKY",
    "NIAGARA",
    "TORONTO",
    "QUEBEC_CITY",
    "CABOT_TRAIL",
    "NORTH_CAPE",
    "TROLLSTIGEN",
    "ATLANTIC_ROAD",
    "ORESUND",
    "JOKULSARLON",
};

/** @brief PropKindE's names. */
const char *const PropNames[] = {
    "PINE",
    "SNOW_PINE",
    "OAK",
    "BUSH",
    "ROCK",
    "BOULDER",
    "CACTUS",
    "MESA",
    "PALM",
    "DEAD_TREE",
    "REEDS",
    "LAMP",
    "BUILDING",
    "TOWER",
    "BILLBOARD",
    "POLE",
    "FENCE",
    "HAYBALE",
    "HOUSE",
    "WINDMILL",
    "NEON_PILLAR",
    "PYRAMID",
    "SNOWBANK",
    "AUTUMN_TREE",
    "BIRCH",
    "CHERRY",
    "TORII",
    "LANTERN",
    "PAGODA",
    "JUNGLE_TREE",
    "FERN",
    "ACACIA",
    "TERMITE_MOUND",
    "GRASS_TUFT",
    "LAVA_ROCK",
    "ICE_SPIKE",
    "CYPRESS",
    "DUTCH_MILL",
    "RUIN",
    "STONE_WALL",
    "CABIN",
    "BAMBOO",
    "HUT",
    "BUTTE",
    "MAILBOX",
    "CONTAINERS",
    "CRANE",
    "CHIMNEY",
    "NEON_TOWER",
    "CRATER",
    "DOME",
    "ANTENNA",
    "CRYSTAL",
    "MUSHROOM",
    "GLOW_SHROOM",
    "ICEBERG",
    "MOSS_TREE",
    "FIREFLIES",
    "BARN",
    "SILO",
    "LIGHTHOUSE",
    "PUMPKIN",
    "GRAVESTONE",
    "LIGHT_TREE",
    "SNOW_HOUSE",
    "OLIVE",
    "POPLAR",
    "UMBRELLA_PINE",
    "SPRUCE",
    "BAOBAB",
    "EUCALYPTUS",
    "JOSHUA_TREE",
    "AGAVE",
    "PRICKLY_PEAR",
    "BANANA",
    "CEDAR",
    "REDWOOD",
    "WAX_PALM",
    "DRAGON_TREE",
    "TREE_FERN",
    "LUPIN",
    "FLOWER_BUSH",
    "SHRUB",
    "BROADLEAF",
    "VINE_ROW",
    "TEA_ROW",
    "DATE_PALM",
    "MANGROVE",
    "SUPERTREE",
    "KARST",
    "SEA_STACK",
    "FAIRY_CHIMNEY",
    "PILLAR",
    "ARCH",
    "DUNE",
    "KOPJE",
    "CHALK_ROCK",
    "MENHIR",
    "MOAI",
    "MONOLITH",
    "TEPUI",
    "VOLCANO_CONE",
    "GRANITE_DOME",
    "HILLOCK",
    "BADLAND",
    "GEYSER",
    "TERRACES",
    "PEAK",
    "COTTAGE",
    "FLAT_HOUSE",
    "CHALET",
    "HALF_TIMBER",
    "ROW_HOUSES",
    "CHURCH",
    "ONION_CHURCH",
    "MOSQUE",
    "STUPA",
    "WAT",
    "TEMPLE_TOWER",
    "STEP_PYRAMID",
    "STONE_PYRAMID",
    "KASBAH",
    "ADOBE",
    "YURT",
    "RONDAVEL",
    "HANOK",
    "GASSHO",
    "HUIZHOU_HOUSE",
    "CASTLE",
    "COLUMNS",
    "AQUEDUCT",
    "ROUND_MILL",
    "WATCHTOWER",
    "FORT",
    "CAPE_DUTCH",
    "GRAIN_ELEVATOR",
    "WATER_TOWER",
    "PUMPJACK",
    "WIND_PUMP",
    "DINER",
    "MOTEL_SIGN",
    "GAS_STATION",
    "CASINO",
    "GLASS_TOWER",
    "SUPERTALL",
    "TV_TOWER",
    "LATTICE_TOWER",
    "PANEL_BLOCK",
    "FAVELA",
    "WATER_VILLA",
    "TEMPLE_GATE",
    "PRAYER_FLAGS",
    "WAYSIDE_CROSS",
    "PARASOL",
    "HEDGE",
    "RANCH_FENCE",
    "POWER_PYLON",
    "BALLOON",
    "SAILBOAT",
    "BOAT",
    "HOUSEBOAT",
    "COW",
    "SHEEP",
    "HORSE",
    "CAMEL",
    "ELEPHANT",
    "GIRAFFE",
    "ZEBRA",
    "KANGAROO",
    "LLAMA",
    "BISON",
    "MOOSE",
    "REINDEER",
    "YAK",
    "PANDA",
    "FLAMINGO",
    "LANDMARK",
    "WATERFALL",
    "BASALT_COLUMNS",
    "STONE_CIRCLE",
    "SHIP",
    "REED_HOUSE",
    "PIPELINE",
    "WARNING_SIGN",
    "TORTOISE",
    "TRULLO",
};

/** @brief BridgeE's names. */
const char *const BridgeNames[] = {
    "BEAM", "VIADUCT", "ARCH", "TRUSS", "SUSPENSION", "CABLE_STAYED", "COVERED", "CAUSEWAY",
};

/** @brief The light presets' names. */
const char *const SkyNames[] = {
    "MORNING",  "NOON", "HAZE", "DESERT", "GOLDEN", "SUNSET",   "DUSK",   "NIGHT",
    "OVERCAST", "RAIN", "MIST", "ALPINE", "ARCTIC", "TROPICAL", "WINTER",
};

/** @brief The compiled landmarks' names, in the order of their variants. */
const char *const LandmarkNames[] = {
    "BIG_BEN",        "TOWER_BRIDGE",   "COLOSSEUM",        "LEANING_TOWER",  "BASILICA",       "SAGRADA",
    "NEUSCHWANSTEIN", "MONT_ST_MICHEL", "BRANDENBURG_GATE", "ACROPOLIS",      "ST_BASIL",       "OPEN_ARMS",
    "LIBERTY",        "OPERA_HOUSE",    "TWIN_TOWERS",      "SPACE_NEEDLE",   "CAPITOL",        "OBELISK",
    "HOLLYWOOD_SIGN", "KUWAIT_TOWERS",  "VICTORY_COLUMN",   "COLOSSI",        "SPHINX",         "BOROBUDUR",
    "HAND",           "ICE_CASTLE",     "FIRE_CRATER",      "TRIUMPHAL_ARCH", "GREAT_ZIMBABWE", "ISLAND_CHURCH",
    "SEA_TORII",
};

static_assert( std::size( BiomeNames ) == static_cast<size_t>( BiomeE::COUNT ), "BiomeNames follows BiomeE" );
static_assert( std::size( PropNames ) == static_cast<size_t>( PropKindE::COUNT ), "PropNames follows PropKindE" );

const char *const ClimateNames[] = { "NONE", "TEMPERATE", "TROPICAL", "ARID", "COLD" };   ///< ClimateE
const char *const ParkNames[] = { "none",    "savanna", "forest", "jungle", "mountain", "desert",
                                  "canyon",  "wetland", "coast",  "steppe", "tundra",   "island" };   ///< ParkE
static_assert( std::size( ParkNames ) == static_cast<size_t>( ParkE::COUNT ), "ParkNames follows ParkE" );
/** @brief The stations a country's countryside can play, by name. */
const std::pair<const char *, int> StationNames[] = {
    { "CITYPOP", StationCityPop },   { "KOTO", StationKoto },        { "BOLLYWOOD", StationBollywood },
    { "DESERT", StationDesert },     { "AFRO", StationAfro },        { "SAMBA", StationSamba },
    { "TANGO", StationTango },       { "ANDES", StationAndes },      { "CARIBBEAN", StationCaribbean },
    { "MARIACHI", StationMariachi }, { "CELTIC", StationCeltic },    { "BALKAN", StationBalkan },
    { "GAMELAN", StationGamelan },   { "OUTBACK", StationOutback },  { "STEPPE", StationSteppe },
    { "NORDIC", StationNordic },     { "ROUTE66", StationRoute66 },  { "LOFI", StationLofi },
    { "KPOP", StationKpop },         { "FADO", StationFado },        { "SCHLAGER", StationSchlager },
    { "POLKA", StationPolka },       { "AFROBEAT", StationAfrobeat }, { "FLAMENCO", 31 },
    { "BHANGRA", 32 },               { "ZYDECO", 33 },               { "BLUEGRASS", 34 },
    { "ALPINE", 35 },                { "TARANTELLA", 36 },           { "SON", 37 },
    { "REGGAE", 38 },                { "CUMBIA", 39 },               { "FORRO", 40 },
    { "RAI", 41 },                   { "ANATOLIA", 42 },             { "PERSIA", 43 },
    { "GUZHENG", 44 },               { "ETHIOPIA", 45 },             { "SOUKOUS", 46 },
    { "MBALAX", 47 },                { "SLACKKEY", 48 },             { "REBETIKO", 49 }
};

/**
 * @brief Keeps a string for good: names and countries the tables point to (one copy of each).
 * @param[in] s  the string
 * @return its lasting copy
 */
const char *keep( const std::string &s )
{
    static std::deque<std::string>                       pool;
    static std::unordered_map<std::string, const char *> index;
    const auto                                           it = index.find( s );
    if ( it != index.end() ) return it->second;
    pool.push_back( s );
    index.emplace( s, pool.back().c_str() );
    return pool.back().c_str();
}

/**
 * @brief The place of a name in a list.
 * @param[in] names  the list
 * @param[in] n      its length
 * @param[in] s      the name
 * @return its index, or -1
 */
int indexOf( const char *const *names, size_t n, const std::string &s )
{
    for ( size_t i = 0; i < n; ++i )
        if ( s == names[i] ) return static_cast<int>( i );
    return -1;
}

int g_errors = 0;   ///< steps and names the files got wrong

const std::vector<std::pair<int, GeoPoint>> &seaAnchors();

/**
 * @brief The ID of every place, by number.
 * @return them
 */
std::vector<std::string> &keys()
{
    static std::vector<std::string> k;
    return k;
}

/**
 * @brief The number of every place by its ID.
 * @return the index
 */
std::unordered_map<std::string, int> &keyIndex()
{
    static std::unordered_map<std::string, int> k;
    return k;
}

/** @brief The words after a step's name. */
struct Args
{
    std::vector<std::string> m_w;   ///< the words

    /**
     * @brief A number.
     * @param[in] i    which word
     * @param[in] def  if there is none
     * @return its value
     */
    float f( size_t i, float def = 0.0f ) const
    {
        return i < m_w.size() ? std::strtof( m_w[i].c_str(), nullptr ) : def;
    }

    /**
     * @brief A colour (RRGGBB).
     * @param[in] i    which word
     * @param[in] def  if there is none
     * @return its value
     */
    uint32_t c( size_t i, uint32_t def = 0 ) const
    {
        return i < m_w.size() ? static_cast<uint32_t>( std::strtoul( m_w[i].c_str(), nullptr, 16 ) ) : def;
    }

    /**
     * @brief A word.
     * @param[in] i  which
     * @return it, or empty
     */
    const std::string &s( size_t i ) const
    {
        static const std::string none;
        return i < m_w.size() ? m_w[i] : none;
    }

    /**
     * @brief The words from one on, joined by spaces.
     * @param[in] i  the first
     * @return them, or empty
     */
    std::string rest( size_t i ) const
    {
        std::string out;
        for ( size_t k = i; k < m_w.size(); ++k ) out += ( out.empty() ? "" : " " ) + m_w[k];
        return out;
    }
};

/** @brief What a step of a place's definition does with its words. */
using StepT = std::function<void( W &, const Args & )>;

/**
 * @brief A landmark's variant by name: the compiled ones first, then those of data/landmarks.
 * @param[in] name  e.g. "BIG_BEN"
 * @return the variant, or -1
 */
int landmarkVariant( const std::string &name )
{
    const int compiled = indexOf( LandmarkNames, std::size( LandmarkNames ), name );
    if ( compiled >= 0 ) return compiled;
    static DataCache<std::unordered_map<std::string, int>> cache;   // (the places name thousands of them)
    const auto &index = cache.get(
        []
        {
            std::unordered_map<std::string, int> out;
            const auto                          &shapes = dataShapes();
            out.reserve( shapes.size() );
            for ( size_t i = 0; i < shapes.size(); ++i ) out.emplace( shapes[i].m_name, static_cast<int>( i ) );
            return out;
        } );
    const auto it = index.find( name );
    return it == index.end() ? -1 : static_cast<int>( std::size( LandmarkNames ) ) + it->second;
}

/**
 * @brief The builder's steps by name.
 * @return the table
 */
const std::unordered_map<std::string, StepT> &steps()
{
    static const std::unordered_map<std::string, StepT> table = {
        { "sun", []( W &w, const Args &a ) { w.sun( a.f( 0 ), a.f( 1 ) ); } },
        { "fog", []( W &w, const Args &a ) { w.fog( a.f( 0 ), a.c( 1 ) ); } },
        { "clouds", []( W &w, const Args &a ) { w.clouds( a.f( 0 ), a.c( 1 ) ); } },
        { "ranges", []( W &w, const Args &a ) { w.ranges( a.c( 0 ), a.c( 1 ), a.f( 2 ) ); } },
        { "peak",
          []( W &w, const Args &a )
          {
              // peak SHAPE OFFSET WIDTH HEIGHT ROCK SNOW SNOWLINE [smoke]
              HorizonPeak p;
              p.m_shape = peakShape( a.s( 0 ) );
              p.m_offset = a.f( 1 );
              p.m_halfWidth = a.f( 2 );
              p.m_height = a.f( 3 );
              const uint32_t rock = a.c( 4 ), snow = a.c( 5 );
              p.m_rock = hx( rock );
              p.m_snow = hx( snow );
              p.m_snowLine = a.f( 6 );
              p.m_smoke = a.s( 7 ) == "smoke";
              if ( p.m_shape == PeakShapeE::NONE || a.m_w.size() < 7 || a.m_w.size() > 8 || ( a.m_w.size() == 8 && !p.m_smoke ) ||
                   !peakFits( p ) )
              {
                  ++g_errors;
                  return;
              }
              w.peak( p );
          } },
        { "sky", []( W &w, const Args &a ) { w.sky( a.c( 0 ), a.c( 1 ) ); } },
        { "rain", []( W &w, const Args &a ) { w.rain( a.f( 0 ) ); } },
        { "snow", []( W &w, const Args &a ) { w.snow( a.f( 0 ) ); } },
        { "look", []( W &w, const Args &a ) { w.look( a.f( 0 ) ); } },
        { "land", []( W &w, const Args &a ) { w.land( a.c( 0 ), a.c( 1 ), a.c( 2 ) ); } },
        { "verge", []( W &w, const Args &a ) { w.verge( a.c( 0 ) ); } },
        { "water", []( W &w, const Args &a ) { w.water( a.c( 0 ), a.f( 1, 0.95f ) ); } },
        { "fresh", []( W &w, const Args & ) { w.fresh(); } },
        { "silt", []( W &w, const Args &a ) { w.silt( a.f( 0 ) ); } },
        { "piste",
          []( W &w, const Args &a )
          {
              // piste [gravel|mixed]: a groomed track of packed snow instead of a road (Piste.h).
              const std::string kind = a.s( 0 );
              if ( !kind.empty() && kind != "gravel" && kind != "mixed" ) ++g_errors;
              w.piste( kind == "gravel" ? PisteE::GRAVEL : kind == "mixed" ? PisteE::MIXED : PisteE::SNOW );
          } },
        { "plastic", []( W &w, const Args &a ) { w.plastic( a.f( 0 ) ); } },
        { "taint", []( W &w, const Args &a ) { w.taint( a.f( 0 ) ); } },
        { "waterpollution", []( W &w, const Args &a ) { w.waterPollution( a.f( 0 ) ); } },
        { "road", []( W &w, const Args &a ) { w.road( a.c( 0 ), a.c( 1, 0xF0F0F0 ) ); } },
        { "kerbs", []( W &w, const Args &a ) { w.kerbs( a.c( 0 ), a.c( 1 ) ); } },
        { "fields",
          []( W &w, const Args &a )
          {
              // fields SHARE [CROP CROP CROP]: without the three colours they stay the model's, or come from the land's.
              if ( a.m_w.size() > 3 )
                  w.fields( a.f( 0 ), a.c( 1 ), a.c( 2 ), a.c( 3 ) );
              else
                  w.fields( a.f( 0 ) );
          } },
        { "shine", []( W &w, const Args &a ) { w.shine( a.f( 0 ) ); } },
        { "hills", []( W &w, const Args &a ) { w.hills( a.f( 0 ), a.f( 1 ), a.f( 2 ), a.f( 3 ) ); } },
        { "sea", []( W &w, const Args &a ) { w.sea( a.f( 0 ), a.f( 1 ), a.f( 2, -4.5f ) ); } },
        { "drive", []( W &w, const Args &a )
          { w.drive( static_cast<int>( a.f( 0 ) ), a.f( 1 ), a.f( 2 ), static_cast<int>( a.f( 3 ) ) ); } },
        { "bends", []( W &w, const Args &a ) { w.bends( a.f( 0 ), a.f( 1 ), a.f( 2 ) ); } },
        { "posts", []( W &w, const Args &a ) { w.posts( a.f( 0 ) ); } },
        { "lamps", []( W &w, const Args &a ) { w.lamps( a.f( 0 ) ); } },
        { "gantries", []( W &w, const Args &a ) { w.gantries( a.f( 0 ) ); } },
        { "rails", []( W &w, const Args & ) { w.rails(); } },
        { "tunnels", []( W &w, const Args &a ) { w.tunnels( a.f( 0 ) ); } },
        { "serpentine", []( W &w, const Args &a )
          { w.serpentine( static_cast<int>( a.f( 0 ) ), a.rest( 1 ).empty() ? nullptr : keep( a.rest( 1 ) ) ); } },
        { "summit", []( W &w, const Args &a ) { w.summit( static_cast<int>( a.f( 0 ) ), keep( a.rest( 1 ) ) ); } },
        { "legend", []( W &w, const Args &a ) { w.legend( keep( a.rest( 0 ) ) ); } },
        { "humps", []( W &w, const Args &a ) { w.humps( static_cast<int>( a.f( 0 ) ) ); } },
        { "local", []( W &w, const Args &a ) { w.local( keep( a.rest( 0 ) ) ); } },
        { "galleries", []( W &w, const Args &a ) { w.galleries( a.f( 0 ) ); } },
        { "snowwalls", []( W &w, const Args &a ) { w.snowWalls( a.f( 0 ) ); } },
        { "bridges",
          []( W &w, const Args &a )
          {
              const int style = indexOf( BridgeNames, std::size( BridgeNames ), a.s( 1 ) );
              if ( style < 0 ) ++g_errors;
              w.bridges( a.f( 0 ), static_cast<BridgeE>( std::max( 0, style ) ), a.c( 2 ) );
          } },
        { "sand", []( W &w, const Args & ) { w.sand(); } },
        { "gravel", []( W &w, const Args &a ) { w.gravel( a.f( 0 ) ); } },
        { "pollution", []( W &w, const Args &a ) { w.pollution( a.f( 0 ) ); } },
        { "climate",
          []( W &w, const Args &a )
          {
              const int c = indexOf( ClimateNames, std::size( ClimateNames ), a.s( 0 ) );
              if ( c < 0 )
                  ++g_errors;
              else
                  w.climate( static_cast<ClimateE>( c ) );
          } },
        { "p",
          []( W &w, const Args &a )
          {
              const int kind = indexOf( PropNames, std::size( PropNames ), a.s( 0 ) );
              if ( kind < 0 )
              {
                  ++g_errors;
                  return;
              }
              w.p( static_cast<PropKindE>( kind ), a.f( 1 ), a.f( 2 ), a.f( 3 ), a.f( 4, 0.8f ), a.f( 5, 1.2f ) );
          } },
        { "c", []( W &w, const Args &a ) { w.c( a.c( 0 ), a.c( 1 ), a.c( 2 ) ); } },
        { "pastel", []( W &w, const Args & ) { w.pastel(); } },
        { "floating", []( W &w, const Args & ) { w.floating(); } },
        { "v",
          []( W &w, const Args &a )
          {
              // The variant of the prop before it. A landmark has its own by name: a "v" there slipped behind the wrong line.
              if ( w.strewsLandmark() )
              {
                  ++g_errors;
                  return;
              }
              w.v( static_cast<int>( a.f( 0 ) ) );
          } },
        { "once", []( W &w, const Args &a ) { w.once( static_cast<int>( a.f( 0, 1.0f ) ) ); } },
        { "windows", []( W &w, const Args &a ) { w.windows( a.c( 0 ) ); } },
        { "landmark",
          []( W &w, const Args &a )
          {
              const int lm = landmarkVariant( a.s( 0 ) );
              if ( lm < 0 )
              {
                  ++g_errors;
                  return;
              }
              w.landmark( lm, a.f( 1 ), a.f( 2 ), a.f( 3, 1.0f ) );
          } },
        { "goal",
          []( W &w, const Args &a )
          {
              const int lm = landmarkVariant( a.s( 0 ) );
              if ( lm < 0 || a.f( 3 ) <= 0.0f )
              {
                  ++g_errors;
                  return;
              }
              w.goal( lm, a.f( 1 ), a.f( 2 ), a.f( 3 ) );
          } },
        { "underwater", []( W &w, const Args & ) { w.underwater(); } },
        { "island", []( W &w, const Args &a ) { w.island( keep( a.s( 0 ) ) ); } },
        { "light", []( W &w, const Args &a ) { w.light( a.f( 0 ), a.f( 1 ), a.f( 2, 1.0f ) ); } },
        { "scatter",
          []( W &w, const Args &a )
          {
              // A landmark shape strewn by chance (coral, kelp, anemones), not once per stage.
              const int lm = landmarkVariant( a.s( 0 ) );
              if ( lm < 0 )
              {
                  ++g_errors;
                  return;
              }
              w.p( PropKindE::LANDMARK, a.f( 1 ), a.f( 2 ), a.f( 3 ), a.f( 4, 0.8f ), a.f( 5, 1.2f ) ).v( lm );
          } },
        { "gorge",
          []( W &w, const Args &a )
          {
              if ( !w.relief( ReliefE::GORGE, a.m_w ) ) ++g_errors;
          } },
        { "cliffs",
          []( W &w, const Args &a )
          {
              if ( !w.relief( ReliefE::CLIFFS, a.m_w ) ) ++g_errors;
          } },
        { "cobbles", []( W &w, const Args & ) { w.cobbles(); } },
        { "tide", []( W &w, const Args & ) { w.tide(); } },
        { "ice", []( W &w, const Args & ) { w.ice(); } },
        { "bendtunnels", []( W &w, const Args &a )
          { w.bendTunnels( a.s( 0 ) == std::string( "ALL" ) ? 255 : static_cast<int>( a.f( 0 ) ) ); } },
        { "shorttunnels", []( W &w, const Args &a ) { w.shortTunnels( static_cast<int>( a.f( 0 ) ) ); } },
        { "rockgallery", []( W &w, const Args & ) { w.rockGallery(); } },
        { "town", []( W &w, const Args & ) { w.town(); } },
        { "nohomes", []( W &w, const Args & ) { w.noHomes(); } },
        { "park",
          []( W &w, const Args &a )
          {
              // park KIND
              const int kind = indexOf( ParkNames, std::size( ParkNames ), a.s( 0 ) );
              if ( kind <= 0 )
                  ++g_errors;
              else
                  w.park( static_cast<ParkE>( kind ) );
          } },
        { "parkname", []( W &w, const Args &a ) { w.parkName( keep( a.rest( 0 ) ) ); } },
        { "roam",
          []( W &w, const Args &a )
          {
              // roam SPECIES COUNTMIN COUNTMAX NEAREST FARTHEST GAIT WEIGHT
              static const char *const gaits[] = { "graze", "walk", "run" };
              RoamRule                 r;
              const int                gait = indexOf( gaits, std::size( gaits ), a.s( 5 ) );
              r.m_species = keep( a.s( 0 ) );
              r.m_countMin = static_cast<int>( a.f( 1 ) );
              r.m_countMax = static_cast<int>( a.f( 2 ) );
              r.m_nearest = a.f( 3 );
              r.m_farthest = a.f( 4 );
              r.m_gait = static_cast<GaitE>( std::max( 0, gait ) );
              r.m_weight = a.f( 6, 1.0f );
              if ( !animalKnown( a.s( 0 ) ) || gait < 0 || r.m_countMin < 1 || r.m_countMax < r.m_countMin ||
                   r.m_farthest <= r.m_nearest || r.m_weight <= 0.0f )
              {
                  ++g_errors;
                  return;
              }
              w.roam( r );
          } },
        { "namealone", []( W &w, const Args & ) { w.nameAlone(); } },
        { "railleft", []( W &w, const Args & ) { w.railLeft(); } },
        { "daylight",
          []( W &w, const Args &a )
          {
              // daylight ZENITH HORIZON SUN INTENSITY ELEVATION AZIMUTH ABOVE BELOW FOG DENSITY NEAR FAR HEIGHT
              w.daylight( a.c( 0 ), a.c( 1 ), a.c( 2 ), a.f( 3 ), a.f( 4 ), a.f( 5 ), a.c( 6 ), a.c( 7 ), a.c( 8 ), a.f( 9 ),
                          a.c( 10 ), a.c( 11 ), a.f( 12 ) );
          } },
        { "env",
          []( W &w, const Args &a )
          {
              if ( !w.env( a.s( 0 ), a.f( 1 ), a.c( 1 ) ) ) ++g_errors;
          } },
        { "ground",
          []( W &w, const Args &a )
          {
              // ground A B FAR ROAD ROAD2 KERB KERB2 LINE SHOULDER WATER
              std::array<uint32_t, 10> colours{};
              for ( size_t i = 0; i < colours.size(); ++i ) colours[i] = a.c( i );
              w.ground( colours );
          } },
        { "surface",
          []( W &w, const Args &a )
          {
              if ( !w.surface( a.s( 0 ), a.f( 1 ) ) ) ++g_errors;
          } },
        { "terrain",
          []( W &w, const Args &a )
          {
              // terrain HILLS WALL_LEFT WALL_RIGHT SEA_LEFT PONDS SEA_RIGHT SEA_LEVEL
              w.terrain( Terrain{ a.f( 0 ), a.f( 1 ), a.f( 2 ), a.f( 3 ), a.f( 4 ), a.f( 5 ), a.f( 6, -4.5f ) } );
          } },
        { "character",
          []( W &w, const Args &a )
          {
              // character GRIP BENDS SHARPNESS HILLS LANES TRAFFIC STATION
              w.drive( static_cast<int>( a.f( 4 ) ), a.f( 5 ), a.f( 0 ), static_cast<int>( a.f( 6 ) ) );
              w.bends( a.f( 1 ), a.f( 2 ), a.f( 3 ) );
          } },
        { "crossing",
          []( W &w, const Args &a )
          {
              // crossing ferry|train|plane: the tour crosses this sea aboard instead of under it
              if ( a.s( 0 ) == "ferry" )
                  w.crossing( CrossingE::FERRY );
              else if ( a.s( 0 ) == "train" )
                  w.crossing( CrossingE::TRAIN );
              else if ( a.s( 0 ) == "plane" )
                  w.crossing( CrossingE::PLANE );
              else
                  ++g_errors;
          } },
        { "swim",
          []( W &w, const Args &a )
          {
              // swim NAME weight liftMin liftMax [countMin countMax] [circle]
              SwimRule   r;
              Args       b = a;
              const auto circle = std::find( b.m_w.begin(), b.m_w.end(), std::string( "circle" ) );
              if ( circle != b.m_w.end() )
              {
                  r.m_circle = true;
                  b.m_w.erase( circle );
              }
              const auto &shapes = dataShapes();
              for ( size_t i = 0; i < shapes.size(); ++i )
                  if ( shapes[i].m_name == a.s( 0 ) && shapes[i].m_creature ) r.m_shape = static_cast<int>( i );
              if ( r.m_shape < 0 )
              {
                  ++g_errors;
                  return;
              }
              r.m_weight = b.f( 1, 1.0f );
              r.m_liftMin = b.f( 2, 2.0f );
              r.m_liftMax = b.f( 3, 10.0f );
              r.m_countMin = static_cast<int>( b.f( 4, 1.0f ) );
              r.m_countMax = std::max( r.m_countMin, static_cast<int>( b.f( 5, static_cast<float>( r.m_countMin ) ) ) );
              w.swim( r );
          } },
        { "drop",
          []( W &w, const Args &a )
          {
              const int kind = indexOf( PropNames, std::size( PropNames ), a.s( 0 ) );
              if ( kind < 0 )
              {
                  ++g_errors;
                  return;
              }
              int variant = -1;
              if ( a.m_w.size() > 1 )
                  variant = static_cast<PropKindE>( kind ) == PropKindE::LANDMARK ? landmarkVariant( a.s( 1 ) )
                                                                                  : static_cast<int>( a.f( 1 ) );
              w.drop( static_cast<PropKindE>( kind ), variant );
          } },
    };
    return table;
}

/** @brief A place's (or a template's) header in a file. */
struct Header
{
    std::string                               m_key;        ///< its ID
    std::string                               m_name;       ///< on screen
    std::string                               m_country;    ///< its country
    std::string                               m_region;     ///< its state or province (may be empty)
    int                                       m_sky = -1;   ///< SkyE (-1: "-", the light of the place it is like)
    bool                                      m_template = false;   ///< a model for places, not a place
    std::vector<std::pair<std::string, Args>> m_steps;              ///< the builder steps
};

/**
 * @brief Reads every place file.
 * @return the places, in the files' order
 */
std::vector<Header> readPlaces()
{
    std::vector<Header> places;
    for ( const std::string &file : dataNames( "places/" ) )
        for ( const std::string &line : dataLines( dataText( file ) ) )
        {
            const bool place = line.rfind( "place ", 0 ) == 0, model = line.rfind( "template ", 0 ) == 0;
            if ( place || model )
            {
                // place ID | NAME | COUNTRY | SKY [| REGION]   or   template ID | SKY
                const std::vector<std::string> parts = splitLine( line.substr( place ? 6 : 9 ), '|' );
                if ( parts.size() < ( place ? 4u : 2u ) )
                {
                    ++g_errors;
                    continue;
                }
                Header h;
                h.m_key = parts[0];
                h.m_template = model;
                if ( place )
                {
                    h.m_name = parts[1];
                    h.m_country = parts[2];
                    if ( parts.size() > 4 ) h.m_region = parts[4];
                }
                const std::string &sky = parts[place ? 3 : 1];
                h.m_sky = sky == "-" ? -1 : indexOf( SkyNames, std::size( SkyNames ), sky );
                if ( h.m_sky < 0 && sky != "-" )
                {
                    ++g_errors;
                    h.m_sky = 0;
                }
                places.push_back( std::move( h ) );
                continue;
            }
            if ( places.empty() )
            {
                ++g_errors;
                continue;
            }
            std::vector<std::string> words = splitLine( line, ' ' );
            std::string              name = words.front();
            words.erase( words.begin() );
            places.back().m_steps.push_back( { name, Args{ std::move( words ) } } );
        }
    return places;
}

/**
 * @brief The countries, read once.
 * @return them, in the file's order
 */
const std::vector<CountryInfo> &countries()
{
    static DataCache<std::vector<CountryInfo>> cache;
    return cache.get(
        []
        {
            std::vector<CountryInfo> out;
            const char *const        lines[] = { "WHITE", "YELLOW", "EDGE", "MEDIAN" };
            const char *const        warns[] = { "TRIANGLE", "YELLOW", "DIAMOND", "BLACK" };
            const char *const        chevrons[] = { "RED", "BLACK", "YELLOW" };
            const char *const        towns[] = { "WHITE", "YELLOW", "RED", "BLUE", "GREEN" };
            for ( const std::string &line : dataLines( dataText( "countries.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, '|' );
                if ( p.size() < 9 )
                {
                    ++g_errors;
                    continue;
                }
                CountryInfo c{};
                c.m_name = keep( p[0] );
                c.m_left = p[1] == "L";
                const int fleet = fleetByName( p[2] );
                c.m_fleet = static_cast<FleetE>( std::max( 0, fleet ) );
                c.m_lines = static_cast<uint8_t>( std::max( 0, indexOf( lines, std::size( lines ), p[3] ) ) );
                c.m_warn = static_cast<uint8_t>( std::max( 0, indexOf( warns, std::size( warns ), p[4] ) ) );
                c.m_chevrons = static_cast<uint8_t>( std::max( 0, indexOf( chevrons, std::size( chevrons ), p[5] ) ) );
                c.m_townSign = static_cast<uint8_t>( std::max( 0, indexOf( towns, std::size( towns ), p[6] ) ) );
                c.m_station = -1;
                for ( const auto &[name, station] : StationNames )
                    if ( p[7] == name ) c.m_station = station;
                c.m_flag = keep( p[8] );
                c.m_land = keep( p.size() > 9 && !p[9].empty() ? p[9] : p[0] );
                if ( fleet < 0 ) ++g_errors;
                out.push_back( c );
            }
            return out;
        } );
}

/** @brief The route and where its places are. */
struct RouteData
{
    std::vector<BiomeE>                    m_route;   ///< in order
    std::vector<std::pair<bool, GeoPoint>> m_where;   ///< by place number
    std::vector<int>                       m_index;   ///< place number -> route position (-1 off the route)
    std::vector<RouteFork>                 m_forks;   ///< by route position
    std::vector<BiomeE>                    m_motorways;   ///< the motorways beside it (data/motorways.txt)
    std::vector<std::vector<int>>          m_beside;      ///< by route position the motorways to drive on instead
    std::vector<int>                       m_nearest;     ///< by motorway the route position nearest to it
};

/**
 * @brief The distance between two points on the globe.
 * @param[in] a  one
 * @param[in] b  the other
 * @return kilometres
 */
float greatCircle( const GeoPoint &a, const GeoPoint &b )
{
    const float k = Tau / 360.0f;
    const float h = std::pow( std::sin( ( b.m_lat - a.m_lat ) * k * 0.5f ), 2.0f ) +
                    std::cos( a.m_lat * k ) * std::cos( b.m_lat * k ) *
                        std::pow( std::sin( ( b.m_lon - a.m_lon ) * k * 0.5f ), 2.0f );
    return 2.0f * 6371.0f * std::asin( std::min( 1.0f, std::sqrt( h ) ) );
}

/**
 * @brief The direction from one point to another.
 * @param[in] a  from
 * @param[in] b  to
 * @return degrees east of north
 */
float bearing( const GeoPoint &a, const GeoPoint &b )
{
    const float k = Tau / 360.0f;
    const float y = std::sin( ( b.m_lon - a.m_lon ) * k ) * std::cos( b.m_lat * k );
    const float x = std::cos( a.m_lat * k ) * std::sin( b.m_lat * k ) -
                    std::sin( a.m_lat * k ) * std::cos( b.m_lat * k ) * std::cos( ( b.m_lon - a.m_lon ) * k );
    return std::atan2( y, x ) / k;
}

/**
 * @brief Which country or state a place belongs to, for the borders the forks stand at.
 * @param[in] biome  the place
 * @return "COUNTRY/STATE"
 */
std::string landOf( BiomeE biome )
{
    const BiomeDef &d = biomeDef( biome );
    return std::string( d.m_country ? d.m_country : "" ) + "/" + ( d.m_region ? d.m_region : "" );
}

/**
 * @brief Finds the forks: where the route crosses a border, a neighbour a little further on is the other choice.
 * @param[in,out] d  the route
 */
void findForks( RouteData &d )
{
    const int n = static_cast<int>( d.m_route.size() );
    d.m_forks.assign( static_cast<size_t>( n ), RouteFork{} );
    auto where = [&]( int pos )
    { return d.m_where[static_cast<size_t>( d.m_route[static_cast<size_t>( ( pos % n + n ) % n )] )].second; };
    auto land = [&]( int pos ) { return landOf( d.m_route[static_cast<size_t>( ( pos % n + n ) % n )] ); };
    for ( int i = 0; i < n; ++i )
    {
        RouteFork &f = d.m_forks[static_cast<size_t>( i )];
        f.m_main = ( i + 1 ) % n;
        const std::string here = land( i ), next = land( i + 1 );
        if ( here == next ) continue;
        // The nearest place that starts another land a little further on (not the next one's, not this one's).
        const GeoPoint at = where( i );
        const float    hop = greatCircle( at, where( i + 1 ) );
        float          best = std::max( 900.0f, hop * 2.5f + 300.0f );
        for ( int j = i + 2; j < i + 40; ++j )
        {
            const std::string other = land( j );
            if ( other == here || other == next || other == land( j - 1 ) ) continue;
            const float dist = greatCircle( at, where( j ) );
            if ( dist < best )
            {
                best = dist;
                f.m_other = j % n;
            }
        }
        if ( f.m_other < 0 ) continue;
        float turn = bearing( at, where( f.m_other ) ) - bearing( at, where( f.m_main ) );
        while ( turn > 180.0f ) turn -= 360.0f;
        while ( turn <= -180.0f ) turn += 360.0f;
        f.m_otherLeft = turn < 0.0f;
    }
}

/**
 * @brief The landmass a place lies on.
 * @param[in] biome  the place
 * @return its island, or its country's landmass (empty off the map)
 */
std::string landmassOf( BiomeE biome )
{
    const BiomeDef &d = biomeDef( biome );
    if ( d.m_island ) return d.m_island;
    if ( !d.m_country ) return {};
    return countryInfo( d.m_country ).m_land ? countryInfo( d.m_country ).m_land : d.m_country;
}

constexpr float  MotorwayReach = 350.0f;   ///< a motorway is offered instead of a place at most so far away (km)
constexpr size_t MotorwayChoice = 3;       ///< and the nearest few of them

/**
 * @brief Finds which motorways run beside which places of the route: in the same country and on the same landmass.
 * @param[in,out] d  the route and its motorways
 */
void findMotorways( RouteData &d )
{
    d.m_beside.assign( d.m_route.size(), {} );
    d.m_nearest.assign( d.m_motorways.size(), 0 );
    std::vector<float> nearest( d.m_motorways.size(), 1e9f );
    for ( size_t i = 0; i < d.m_route.size(); ++i )
    {
        const BiomeE    place = d.m_route[i];
        const BiomeDef &def = biomeDef( place );
        if ( !def.m_country ) continue;
        const std::string                  land = landmassOf( place );
        std::vector<std::pair<float, int>> near;
        for ( size_t m = 0; m < d.m_motorways.size(); ++m )
        {
            const BiomeE way = d.m_motorways[m];
            const char  *country = biomeDef( way ).m_country;
            if ( !country || std::strcmp( country, def.m_country ) != 0 || landmassOf( way ) != land ) continue;
            const float km = greatCircle( d.m_where[static_cast<size_t>( place )].second,
                                          d.m_where[static_cast<size_t>( way )].second );
            if ( km < nearest[m] )
            {
                nearest[m] = km;
                d.m_nearest[m] = static_cast<int>( i );
            }
            // A road that is a motorway itself needs none beside it.
            if ( km <= MotorwayReach && def.m_road != RoadE::MOTORWAY )
                near.emplace_back( km, MotorwayPos + static_cast<int>( m ) );
        }
        std::sort( near.begin(), near.end() );
        if ( near.size() > MotorwayChoice ) near.resize( MotorwayChoice );
        for ( const auto &[km, pos] : near ) d.m_beside[i].push_back( pos );
    }
}

/**
 * @brief The route, read once.
 * @return it
 */
const RouteData &routeData()
{
    static DataCache<RouteData> cache;
    return cache.get(
        []
        {
            RouteData d;
            const int count = biomeCount();
            d.m_where.resize( static_cast<size_t>( count ) );
            d.m_index.assign( static_cast<size_t>( count ), -1 );
            for ( const std::string &line : dataLines( dataText( "route.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, ' ' );
                const int                      id = p.empty() ? -1 : biomeId( p[0] );
                if ( id < 0 || p.size() < 3 )
                {
                    ++g_errors;
                    continue;
                }
                d.m_index[static_cast<size_t>( id )] = static_cast<int>( d.m_route.size() );
                d.m_route.push_back( static_cast<BiomeE>( id ) );
                d.m_where[static_cast<size_t>( id )] = { true, GeoPoint{ std::strtof( p[1].c_str(), nullptr ),
                                                                         std::strtof( p[2].c_str(), nullptr ) } };
            }
            for ( const std::string &line : dataLines( dataText( "motorways.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, ' ' );
                const int                      id = p.empty() ? -1 : biomeId( p[0] );
                if ( id < 0 || p.size() < 3 || d.m_index[static_cast<size_t>( id )] >= 0 )
                {
                    ++g_errors;
                    continue;
                }
                d.m_motorways.push_back( static_cast<BiomeE>( id ) );
                d.m_where[static_cast<size_t>( id )] = { true, GeoPoint{ std::strtof( p[1].c_str(), nullptr ),
                                                                         std::strtof( p[2].c_str(), nullptr ) } };
            }
            findForks( d );
            findMotorways( d );
            return d;
        } );
}

constexpr float HomeBudget = 0.05f;   ///< the most a place strews of the shapes at home there, per segment and side
constexpr float HomeShared = 0.018f;  ///< how much of it is left at least for its country's shapes, beside its own
constexpr float TownOwn = 0.032f;     ///< how much of its own a town strews: something of it every 80 m of street

/** @brief A shape at home somewhere: how its places strew it (a "home" line of data/landmarks). */
struct Home
{
    int     m_variant = 0;        ///< the LANDMARK variant
    float   m_chance = 0.0f;      ///< per segment and side
    float   m_nearest = 8.0f;     ///< from the road's edge (m)
    float   m_farthest = 80.0f;   ///< and at most
    float   m_scaleMin = 0.85f;   ///< smallest scale
    float   m_scaleMax = 1.15f;   ///< largest
    uint8_t m_climates = 0;       ///< ClimateE bits it keeps to (0: any)
    int8_t  m_coast = 0;          ///< 1 only beside the sea, -1 never
    int8_t  m_town = 0;           ///< 1 only where street lamps stand, -1 never
    int8_t   m_park = 0;          ///< 0 not in parks, 1 also in parks ("park"), 2 only in parks ("parkonly")
    uint16_t m_parkKinds = 0;     ///< bit (1 << ParkE) of "parkonly=KIND" (0: any kind)
    bool    m_water = false;      ///< on the sea (boats)
    bool    m_pastel = false;     ///< colour A changes per object
    bool m_stand = false;    ///< a roadside stand: the car crashes into it, its chance is its region's own (no budget)
    uint8_t m_seasons = 0;   ///< PropRule::m_seasons
    When    m_when;          ///< "on", "from", "term": only at its time (no budget, it takes nothing from the others)
    bool    m_climb = false;   ///< PropRule::m_climb
    bool    m_shore = false;   ///< PropRule::m_shore
    bool    m_free = false;    ///< PropRule::m_free
    bool    m_away = false;    ///< PropRule::m_away
    Where   m_barred;          ///< everywhere but where its line's words are left out
};

/**
 * @brief Whether a place suits a home's tags.
 * @param[in] h  the home
 * @param[in] d      the place
 * @param[in] named  the home's line names this very place ("place:ID")
 * @return true if it may be strewn there
 */
bool homeFits( const Home &h, const BiomeDef &d, bool named )
{
    // A track across Antarctica takes only what names that very place.
    if ( d.m_piste && !named ) return false;
    // A national park takes only what is tagged for it, and what names that very place.
    if ( d.m_park != ParkE::NONE )
    {
        if ( h.m_park == 0 && !named ) return false;
        if ( h.m_parkKinds && !( h.m_parkKinds & ( 1u << static_cast<unsigned>( d.m_park ) ) ) ) return false;
    }
    else if ( h.m_park == 2 )
        return false;
    const bool sea = d.m_terrain.m_waterLeft > 0.5f || d.m_terrain.m_waterRight > 0.5f;
    const bool town = builtUp( d );
    if ( h.m_climates && !( h.m_climates & ( 1u << static_cast<unsigned>( d.m_climate ) ) ) ) return false;
    if ( ( h.m_coast > 0 || h.m_water || h.m_shore ) && !sea ) return false;
    if ( h.m_coast < 0 && sea ) return false;
    return !( ( h.m_town > 0 && !town ) || ( h.m_town < 0 && town ) );
}

/**
 * @brief Strews the data shapes in the places they call home ("home WHERE, WHERE | chance nearest farthest [smin smax]
 *        | tags"): a place takes the shapes of its country, its "COUNTRY:REGION", its "fleet:NAME" and its "place:ID",
 *        their chances scaled down where more than HomeBudget would come, its own ones less than its country's.
 * @param[in,out] table   the biomes, the places among them
 * @param[in]     places  the places' headers
 * @param[in]     ids     their biome numbers
 */
void addHomes( std::vector<BiomeDef> &table, const std::vector<Header> &places, const std::vector<int> &ids )
{
    std::unordered_map<std::string, std::string> fleetOf;   // country -> "fleet:NAME"
    for ( const CountryInfo &c : countries() )
        fleetOf.emplace( c.m_name, std::string( "fleet:" ) + fleetName( c.m_fleet ) );
    std::unordered_map<std::string, std::vector<Home>> homes;   // by where
    for ( const auto &[country, fleet] : fleetOf )
    {
        homes.emplace( country, std::vector<Home>{} );
        homes.emplace( fleet, std::vector<Home>{} );
    }
    homes.emplace( "all", std::vector<Home>{} );
    for ( const Header &h : places )
    {
        homes.emplace( "place:" + h.m_key, std::vector<Home>{} );
        if ( !h.m_country.empty() && h.m_country != "-" ) homes.emplace( h.m_country, std::vector<Home>{} );
        if ( !h.m_region.empty() ) homes.emplace( h.m_country + ":" + h.m_region, std::vector<Home>{} );
    }
    const auto &shapes = dataShapes();
    // A "home" line without '|' on a shape that drives only says where it drives: it is strewn nowhere.
    auto drivesOnly = [&]( size_t s )
    {
        return !shapes[s].m_drives.empty() &&
               std::all_of( shapes[s].m_homes.begin(), shapes[s].m_homes.end(),
                            []( const std::string &l ) { return l.find( '|' ) == std::string::npos; } );
    };
    // The name a word of a "home" line has in that map; a word left out has none.
    auto homeKey = []( const WhereWord &w ) -> std::string
    {
        std::string name = w.m_name;
        if ( w.m_kind == WhereKindE::FLEET ) return "fleet:" + name;
        if ( w.m_kind == WhereKindE::PLACE ) return "place:" + name;
        if ( w.m_kind == WhereKindE::REGION )
            if ( const size_t slash = name.find( '/' ); slash != std::string::npos ) name[slash] = ':';
        return name;
    };
    for ( size_t s = 0; s < shapes.size(); ++s )
    {
        // The "drives" lines: they read, their places exist, and the shape has a home to drive in.
        for ( const std::string &line : shapes[s].m_drives )
        {
            DrivesRule rule;
            const bool good = parseDrives( line, rule ) && !shapes[s].m_homes.empty();
            if ( good ) continue;
            ++g_errors;
            TraceLog( LOG_WARNING, "SUNSTREAK: %s: drives %s", shapes[s].m_name.c_str(), line.c_str() );
        }
        for ( const std::string &line : shapes[s].m_homes )
        {
            const std::vector<std::string> p = splitLine( line, '|' );
            if ( p.size() == 1 && !shapes[s].m_drives.empty() )
            {
                for ( const WhereWord &w : whereWords( p[0] ) )
                    if ( !homes.count( homeKey( w ) ) )
                    {
                        ++g_errors;
                        TraceLog( LOG_WARNING, "SUNSTREAK: %s: no home %s in \"%s\"", shapes[s].m_name.c_str(),
                                  w.m_name.c_str(), line.c_str() );
                    }
                continue;
            }
            const std::vector<std::string> n = p.size() > 1 ? splitLine( p[1], ' ' ) : std::vector<std::string>{};
            if ( n.size() < 3 )
            {
                ++g_errors;
                continue;
            }
            Home h;
            h.m_variant = compiledLandmarks() + static_cast<int>( s );
            h.m_chance = std::strtof( n[0].c_str(), nullptr );
            h.m_nearest = std::strtof( n[1].c_str(), nullptr );
            h.m_farthest = std::strtof( n[2].c_str(), nullptr );
            if ( n.size() >= 5 )
            {
                h.m_scaleMin = std::strtof( n[3].c_str(), nullptr );
                h.m_scaleMax = std::strtof( n[4].c_str(), nullptr );
            }
            const std::vector<std::string> tags = p.size() > 2 ? splitLine( p[2], ' ' ) : std::vector<std::string>{};
            for ( size_t t = 0; t < tags.size(); ++t )
            {
                const std::string &tag = tags[t];
                // ("winter" here is the season, as it has always been.)
                if ( tag != "winter" )
                    if ( const int read = readWhen( tags, t, h.m_when ); read != 0 )
                    {
                        if ( read < 0 )
                        {
                            ++g_errors;
                            TraceLog( LOG_WARNING, "SUNSTREAK: %s: a wrong time in \"%s\"", shapes[s].m_name.c_str(),
                                      line.c_str() );
                        }
                        continue;
                    }
                std::string upper = tag;
                std::transform( upper.begin(), upper.end(), upper.begin(),
                                []( unsigned char c ) { return static_cast<char>( std::toupper( c ) ); } );
                const int climate = indexOf( ClimateNames, std::size( ClimateNames ), upper );
                if ( climate > 0 )
                    h.m_climates = static_cast<uint8_t>( h.m_climates | ( 1u << static_cast<unsigned>( climate ) ) );
                else if ( tag == "coast" )
                    h.m_coast = 1;
                else if ( tag == "inland" )
                    h.m_coast = -1;
                else if ( tag == "town" )
                    h.m_town = 1;
                else if ( tag == "country" )
                    h.m_town = -1;
                else if ( tag == "park" )
                    h.m_park = 1;
                else if ( tag == "parkonly" )
                    h.m_park = 2;
                else if ( tag.rfind( "parkonly=", 0 ) == 0 &&
                          indexOf( ParkNames, std::size( ParkNames ), tag.substr( 9 ) ) > 0 )
                {
                    h.m_park = 2;
                    h.m_parkKinds = static_cast<uint16_t>(
                        h.m_parkKinds | ( 1u << indexOf( ParkNames, std::size( ParkNames ), tag.substr( 9 ) ) ) );
                }
                else if ( tag == "water" )
                    h.m_water = true;
                else if ( tag == "pastel" )
                    h.m_pastel = true;
                else if ( tag == "stand" )
                    h.m_stand = true;
                else if ( tag == "climb" )
                    h.m_climb = true;
                else if ( tag == "shore" )
                    h.m_shore = true;
                else if ( tag == "free" )
                    h.m_free = true;
                else if ( tag == "away" )
                    h.m_away = true;
                else if ( tag == "spring" || tag == "summer" || tag == "autumn" || tag == "winter" )
                    h.m_seasons = static_cast<uint8_t>( h.m_seasons | ( tag == "spring"   ? 1u
                                                                        : tag == "summer" ? 2u
                                                                        : tag == "autumn" ? 4u
                                                                                          : 8u ) );
                else
                {
                    ++g_errors;
                    TraceLog( LOG_WARNING, "SUNSTREAK: %s: no tag %s", shapes[s].m_name.c_str(), tag.c_str() );
                }
            }
            const std::vector<WhereWord> words = whereWords( p[0] );
            // The words left out bar the places they name, whatever else calls them in.
            std::string barred = "all";
            for ( const WhereWord &w : words )
                if ( w.m_not )
                    barred += ", -" +
                              std::string( w.m_kind == WhereKindE::FLEET     ? "fleet:"
                                           : w.m_kind == WhereKindE::PLACE   ? "place:"
                                           : w.m_kind == WhereKindE::REGION  ? "region:"
                                                                             : "country:" ) +
                              w.m_name;
            parseWhere( barred, h.m_barred, "shapes", line );
            for ( const WhereWord &w : words )
            {
                if ( w.m_not ) continue;
                const auto it = homes.find( homeKey( w ) );
                if ( it != homes.end() )
                {
                    it->second.push_back( h );
                    continue;
                }
                ++g_errors;   // no such country, region, fleet or place
                TraceLog( LOG_WARNING, "SUNSTREAK: %s: no home %s in \"%s\"", shapes[s].m_name.c_str(), w.m_name.c_str(),
                          line.c_str() );
            }
        }
    }
    // Each place's homes: its own, its region's, its country's, its fleet's.
    std::vector<std::vector<std::string>>                keysOf( places.size() );
    std::unordered_map<std::string, std::vector<size_t>> placesOf;
    for ( size_t i = 0; i < places.size(); ++i )
    {
        const Header &place = places[i];
        if ( ids[i] >= MaxBiomes || place.m_country.empty() || place.m_country == "-" ||
             table[static_cast<size_t>( ids[i] )].m_underwater || table[static_cast<size_t>( ids[i] )].m_noHomes )
            continue;
        keysOf[i].push_back( "place:" + place.m_key );
        if ( !place.m_region.empty() ) keysOf[i].push_back( place.m_country + ":" + place.m_region );
        keysOf[i].push_back( place.m_country );
        const auto fleet = fleetOf.find( place.m_country );
        if ( fleet != fleetOf.end() ) keysOf[i].push_back( fleet->second );
        keysOf[i].push_back( "all" );
        for ( const std::string &key : keysOf[i] ) placesOf[key].push_back( i );
    }
    // "town" and "country" only choose among a home's places: where none of them suits, they are dropped.
    for ( auto &[key, list] : homes )
        for ( Home &h : list )
        {
            if ( h.m_town == 0 ) continue;
            const auto it = placesOf.find( key );
            if ( it == placesOf.end() ) continue;
            if ( std::none_of( it->second.begin(), it->second.end(),
                               [&]( size_t i )
                               { return homeFits( h, table[static_cast<size_t>( ids[i] )], key.rfind( "place:", 0 ) == 0 ); } ) )
                h.m_town = 0;
        }
    std::vector<bool> strewn( shapes.size(), false );
    for ( size_t i = 0; i < places.size(); ++i )
    {
        if ( keysOf[i].empty() ) continue;
        BiomeDef                 &d = table[static_cast<size_t>( ids[i] )];
        std::vector<const Home *> mine;
        size_t                    own = 0;   // the first so many name this place or its region
        float                     ownSum = 0.0f, sharedSum = 0.0f;
        for ( const std::string &key : keysOf[i] )
        {
            const auto it = homes.find( key );
            if ( it == homes.end() ) continue;
            for ( const Home &h : it->second )
                if ( homeFits( h, d, key.rfind( "place:", 0 ) == 0 ) && whereFits( h.m_barred, d.m_is ) && std::none_of( mine.begin(), mine.end(),
                                                       [&]( const Home *m ) { return m->m_variant == h.m_variant; } ) )
                {
                    // (The keys come in the order place, region, country, part of the world, all.)
                    const bool particular = key.rfind( "place:", 0 ) == 0 ||
                                            ( key.rfind( "fleet:", 0 ) != 0 && key.find( ':' ) != std::string::npos );
                    mine.push_back( &h );
                    if ( particular ) own = mine.size();
                    ( particular ? ownSum : sharedSum ) += h.m_stand || h.m_when.any() ? 0.0f : h.m_chance;
                }
        }
        // What is a place's own comes first; its country's shapes share what is left. A town shows its own often.
        const float ownMost = HomeBudget - HomeShared;
        float       kOwn = ownSum > ownMost ? ownMost / ownSum : 1.0f;
        if ( builtUp( d ) && ownSum > 0.0f ) kOwn = std::min( TownOwn / ownSum, 2.5f );
        const float left = std::max( HomeBudget - ownSum * kOwn, HomeShared );
        const float kShared = sharedSum > left ? left / sharedSum : 1.0f;
        // (What comes only at its time stands last: the others keep their places in the list, and with them their spots.)
        std::vector<size_t> order;
        for ( const bool timed : { false, true } )
            for ( size_t n = 0; n < mine.size(); ++n )
                if ( mine[n]->m_when.any() == timed ) order.push_back( n );
        for ( const size_t n : order )
        {
            const Home *h = mine[n];
            const float k = n < own ? kOwn : kShared;
            PropRule r{};
            r.m_kind = PropKindE::LANDMARK;
            r.m_chance = h->m_stand || h->m_when.any() ? h->m_chance : h->m_chance * k;
            r.m_when = h->m_when;
            r.m_nearest = h->m_nearest;
            r.m_farthest = h->m_farthest;
            r.m_scaleMin = h->m_scaleMin;
            r.m_scaleMax = h->m_scaleMax;
            r.m_onWater = h->m_water;
            r.m_pastel = h->m_pastel;
            r.m_radius = h->m_stand ? 1.3f : 0.0f;
            r.m_seasons = h->m_seasons;
            r.m_climb = h->m_climb;
            r.m_shore = h->m_shore;
            r.m_free = h->m_free;
            r.m_away = h->m_away;
            r.m_coast = h->m_coast > 0;
            r.m_own = n < own && builtUp( d ) && !h->m_stand && !h->m_when.any() && !h->m_water && !h->m_shore && !h->m_climb && h->m_coast <= 0;
            r.m_variant = static_cast<int16_t>( h->m_variant );
            d.m_props.push_back( r );
            strewn[static_cast<size_t>( h->m_variant - compiledLandmarks() )] = true;
        }
    }
    // A shape that calls somewhere home and stands nowhere: a misspelt name or tags no place there has.
    for ( size_t s = 0; s < shapes.size(); ++s )
        if ( !shapes[s].m_homes.empty() && !strewn[s] && !drivesOnly( s ) )
        {
            std::fprintf( stderr, "data/landmarks, %s: its home line fits no place\n", shapes[s].m_name.c_str() );
            ++g_errors;
            TraceLog( LOG_WARNING, "SUNSTREAK: %s is at home in no place", shapes[s].m_name.c_str() );
        }
}

}   // namespace

void applyAltitudes( std::vector<BiomeDef> &table )
{
    std::unordered_map<std::string, float> heights;
    for ( const std::string &line : dataLines( dataText( "altitudes.txt" ) ) )
    {
        const std::vector<std::string> p = splitLine( line, ' ' );
        if ( p.size() != 2 )
        {
            ++g_errors;
            continue;
        }
        heights[p[0]] = std::strtof( p[1].c_str(), nullptr );
    }
    size_t used = 0;
    for ( size_t i = 0; i < table.size(); ++i )
    {
        const auto it = heights.find( biomeKeyAt( i ) );
        if ( it == heights.end() ) continue;
        table[i].m_altitude = it->second;
        ++used;
    }
    g_errors += static_cast<int>( heights.size() - used );
}

void strewLitter( std::vector<BiomeDef> &table )
{
    // What each litter shape says: its chance, its distances, whether it is solid, the fleets that have it.
    struct Litter
    {
        int      m_variant;
        float    m_chance, m_nearest, m_farthest;
        bool     m_solid = false;
        Where    m_where;
    };
    std::vector<Litter> litter;
    const auto         &shapes = dataShapes();
    for ( size_t s = 0; s < shapes.size(); ++s )
    {
        if ( shapes[s].m_litter.empty() ) continue;
        // litter CHANCE NEAREST FARTHEST [solid] | WHERE
        const std::vector<std::string> f = splitLine( shapes[s].m_litter, '|' );
        const std::vector<std::string> w = splitLine( f.empty() ? std::string() : f[0], ' ' );
        Litter                         l{ compiledLandmarks() + static_cast<int>( s ), 0.0f, 0.0f, 0.0f };
        if ( w.size() >= 3 )
        {
            l.m_chance = std::strtof( w[0].c_str(), nullptr );
            l.m_nearest = std::strtof( w[1].c_str(), nullptr );
            l.m_farthest = std::strtof( w[2].c_str(), nullptr );
        }
        for ( size_t k = 3; k < w.size(); ++k )
        {
            if ( w[k] == "solid" )
                l.m_solid = true;
            else
                ++g_errors;
        }
        if ( w.size() < 3 || l.m_chance <= 0.0f || f.size() != 2 ||
             !parseWhere( f[1], l.m_where, "shapes", shapes[s].m_litter ) )
        {
            ++g_errors;
            TraceLog( LOG_WARNING, "SUNSTREAK: %s: litter CHANCE NEAREST FARTHEST [solid] | WHERE",
                      shapes[s].m_name.c_str() );
            continue;
        }
        litter.push_back( l );
    }
    for ( BiomeDef &d : table )
    {
        // Nothing at an index of 35, the full chance from 85.
        const float amount = clampf( ( d.m_pollution - 35.0f ) / 50.0f, 0.0f, 1.0f );
        if ( !d.m_country || d.m_underwater || d.m_park != ParkE::NONE || d.m_piste || amount <= 0.0f ) continue;   // (parks and the ice are kept clean)
        for ( const Litter &l : litter )
        {
            if ( !whereFits( l.m_where, d.m_is ) ) continue;
            PropRule r{};
            r.m_kind = PropKindE::LANDMARK;
            r.m_chance = l.m_chance * amount;
            r.m_nearest = l.m_nearest;
            r.m_farthest = l.m_farthest;
            const bool small = l.m_chance >= 0.015f;   // drawn larger, to be seen at speed
            r.m_scaleMin = small ? 1.3f : 0.85f;
            r.m_scaleMax = small ? 1.7f : 1.15f;
            r.m_variant = static_cast<int16_t>( l.m_variant );
            r.m_soft = !l.m_solid;
            d.m_props.push_back( r );
        }
    }
}

void addDataPlaces( std::vector<BiomeDef> &table )
{
    std::vector<Header> all = readPlaces(), places, models;
    for ( Header &h : all ) ( h.m_template ? models : places ).push_back( std::move( h ) );
    // Numbers: a compiled biome's, or the next free one.
    keys().assign( std::begin( BiomeNames ), std::end( BiomeNames ) );
    std::vector<int> ids;
    for ( const Header &h : places )
    {
        int id = indexOf( BiomeNames, std::size( BiomeNames ), h.m_key );
        if ( id < 0 )
        {
            const auto it = std::find( keys().begin(), keys().end(), h.m_key );
            if ( it != keys().end() )
                id = static_cast<int>( it - keys().begin() );
            else
            {
                id = static_cast<int>( keys().size() );
                keys().push_back( h.m_key );
            }
        }
        ids.push_back( id );
    }
    if ( keys().size() > static_cast<size_t>( MaxBiomes ) ) keys().resize( static_cast<size_t>( MaxBiomes ) );
    table.resize( std::max( table.size(), keys().size() ) );
    keyIndex().clear();
    for ( size_t i = 0; i < keys().size(); ++i ) keyIndex().emplace( keys()[i], static_cast<int>( i ) );

    // Templates are built into a table of their own, places into the biome table; "like" may name either, and a place
    // it names is built first wherever it stands in the files.
    std::vector<BiomeDef>                models_( models.size() );
    std::unordered_map<std::string, int> modelIndex, placeIndex;
    for ( size_t i = 0; i < models.size(); ++i ) modelIndex.emplace( models[i].m_key, static_cast<int>( i ) );
    for ( size_t i = 0; i < places.size(); ++i ) placeIndex.emplace( places[i].m_key, static_cast<int>( i ) );
    std::vector<uint8_t> modelState( models.size(), 0 ),
        placeState( places.size(), 0 );   // 0 to do, 1 building, 2 done
    const auto                         &named = steps();
    std::function<void( bool, size_t )> build = [&]( bool model, size_t i )
    {
        std::vector<uint8_t> &state = model ? modelState : placeState;
        if ( state[i] ) return;   // done, or a loop of "like"s (left as far as it got)
        state[i] = 1;
        const Header &h = model ? models[i] : places[i];
        const bool    dark = h.m_sky < 0;
        BiomeDef     *target = model ? models_.data() : table.data();
        const size_t  slot = model ? i : static_cast<size_t>( ids[i] );
        W w( target, static_cast<BiomeE>( slot ), keep( model ? h.m_key : h.m_name ),
             model || h.m_country == "-" ? nullptr : keep( h.m_country ), static_cast<SkyE>( dark ? 0 : h.m_sky ) );
        if ( !h.m_region.empty() ) target[slot].m_region = keep( h.m_region );
        for ( const auto &[name, args] : h.m_steps )
        {
            const int before = g_errors;
            const struct Tell
            {   // Names the line that is wrong, for whoever writes the data.
                const int                &m_before;
                const std::string        &m_name;
                const Args               &m_args;
                const std::string        &m_key;
                ~Tell()
                {
                    if ( g_errors == m_before ) return;
                    std::string line = m_name;
                    for ( const std::string &word : m_args.m_w ) line += " " + word;
                    std::fprintf( stderr, "data/places, %s: \"%s\" is wrong\n", m_key.c_str(), line.c_str() );
                }
            } tell{ before, name, args, h.m_key };
            if ( name == "like" )
            {
                const std::string &src = args.s( 0 );
                const auto         m = modelIndex.find( src );
                const auto         p = placeIndex.find( src );
                if ( m != modelIndex.end() )
                {
                    build( true, static_cast<size_t>( m->second ) );
                    w.from( models_[static_cast<size_t>( m->second )], dark );
                }
                else if ( p != placeIndex.end() )
                {
                    build( false, static_cast<size_t>( p->second ) );
                    w.from( table[static_cast<size_t>( ids[static_cast<size_t>( p->second )] )], dark );
                }
                else if ( indexOf( BiomeNames, std::size( BiomeNames ), src ) >= 0 )
                    w.from( table[static_cast<size_t>( indexOf( BiomeNames, std::size( BiomeNames ), src ) )],
                            dark );   // a compiled biome
                else
                    ++g_errors;
                continue;
            }
            const auto step = named.find( name );
            if ( step == named.end() )
                ++g_errors;
            else
                step->second( w, args );
        }
        w.fieldTones();
        pisteDefaults( target[slot] );
        state[i] = 2;
    };
    for ( size_t i = 0; i < models.size(); ++i ) build( true, i );
    for ( size_t i = 0; i < places.size(); ++i )
        if ( ids[i] < MaxBiomes ) build( false, i );
    for ( size_t i = 0; i < table.size(); ++i )
    {
        PlaceIs &is = table[i].m_is;
        is = countryPlace( table[i].m_country );
        is.m_region = addRegion( is.m_country, table[i].m_region );
        is.m_key = static_cast<int>( i );
        is.m_park = table[i].m_park != ParkE::NONE;
    }
    addHomes( table, places, ids );
}

int compiledLandmarks()
{
    return static_cast<int>( std::size( LandmarkNames ) );
}

int landmarkCount()
{
    return compiledLandmarks() + static_cast<int>( dataShapes().size() );
}

std::string landmarkName( int variant )
{
    if ( variant >= 0 && variant < compiledLandmarks() ) return LandmarkNames[variant];
    const auto  &shapes = dataShapes();
    const size_t i = static_cast<size_t>( std::max( 0, variant - compiledLandmarks() ) );
    return variant >= compiledLandmarks() && i < shapes.size() ? shapes[i].m_name : std::string();
}

std::string landmarkTitle( const std::string &name )
{
    // Short words that belong to the name; any other two letters before an underscore are a code of the data files.
    static const char *const words[] = { "CN", "DC", "EL", "EV", "HK", "LA", "NY", "NZ", "OX", "PO", "RV", "SF", "ST", "TV", "UK", "US" };
    std::string              title = name;
    if ( title.size() > 4 && title[2] == '_' &&
         std::none_of( std::begin( words ), std::end( words ), [&]( const char *w ) { return title.compare( 0, 2, w ) == 0; } ) )
        title.erase( 0, 3 );
    // The shapes of a town (FL_) and of a landscape (OW_) name it by a code first: FL_JAX_TREATY_OAK is the treaty oak.
    static const char *const codes[] = { "ALA",  "ALB",  "ALEX", "ALG", "AST", "AUR", "AZUR",  "BAV", "BLR", "BOH", "BSK",
                                         "CAM",  "CASA", "CHAMP", "CHIS", "DALM", "DAM", "DAR", "DOL", "DYU", "ESS", "FIN",
                                         "GLOCK", "IRON", "ISF", "JOK",  "JUT", "KHB", "KRU", "KUW",   "LAV", "LI",  "MET", "MOS",
                                         "MSH",  "NCAPE", "NSK", "PEL", "RAM", "RING", "SALZ", "SAM", "SPB", "STEL", "TAS",
                                         "TYN",  "UB",   "VGG",  "VLA" };
    const size_t after = title.find( '_' );
    if ( after != std::string::npos && after + 1 < title.size() )
    {
        const std::string first = title.substr( 0, after );
        if ( ( name.compare( 0, 3, "FL_" ) == 0 && after <= 5 ) ||
             ( name.compare( 0, 3, "OW_" ) == 0 &&
               ( ( after == 2 && first != "ST" && first != "EL" && first != "LA" && first != "TV" && first != "OX" && first != "KO" && first != "SA" ) ||
                 std::find( std::begin( codes ), std::end( codes ), first ) != std::end( codes ) ) ) )
            title.erase( 0, after + 1 );
    }
    std::replace( title.begin(), title.end(), '_', ' ' );
    return title;
}

int landmarkByName( const std::string &name )
{
    return landmarkVariant( name );
}

int propKindByName( const std::string &name )
{
    return indexOf( PropNames, std::size( PropNames ), name );
}

void resetDataErrors()
{
    g_errors = 0;
}

int stationByName( std::string_view name )
{
    for ( const auto &[known, station] : StationNames )
        if ( name == known ) return station;
    return -1;
}

int dataErrors()
{
    biomeCount();
    worldRoute();
    countries();
    seaAnchors();
    return g_errors;
}

int biomeId( std::string_view key )
{
    biomeCount();
    const auto it = keyIndex().find( std::string( key ) );
    return it != keyIndex().end() ? it->second : -1;
}

const std::string &biomeKey( BiomeE biome )
{
    static const std::string none;
    biomeCount();
    const size_t i = static_cast<size_t>( biome );
    return i < keys().size() ? keys()[i] : none;
}

const std::string &biomeKeyAt( size_t index )
{
    static const std::string none;
    return index < keys().size() ? keys()[index] : none;
}

int placeNumber( std::string_view key )
{
    const auto it = keyIndex().find( std::string( key ) );
    return it != keyIndex().end() ? it->second : -1;
}

const CountryInfo &countryInfo( const char *country )
{
    static const CountryInfo fallback = { "", false, FleetE::EUROPE, 0, 0, 0, 0, "H FFFFFF", -1, nullptr };
    if ( !country ) return fallback;
    for ( const CountryInfo &c : countries() )
        if ( std::strcmp( c.m_name, country ) == 0 ) return c;
    return fallback;
}

int countryIndex( const char *country )
{
    if ( !country ) return -1;
    const auto &list = countries();
    for ( size_t i = 0; i < list.size(); ++i )
        if ( std::strcmp( list[i].m_name, country ) == 0 ) return static_cast<int>( i );
    return -1;
}

int countryTableSize()
{
    return static_cast<int>( countries().size() );
}

const CountryInfo &countryAt( int index )
{
    return index >= 0 && index < countryTableSize() ? countries()[static_cast<size_t>( index )]
                                                    : countryInfo( nullptr );
}

const std::vector<BiomeE> &worldRoute()
{
    return routeData().m_route;
}

const std::vector<BiomeE> &motorways()
{
    return routeData().m_motorways;
}

bool besideRoute( BiomeE place )
{
    const auto &ways = motorways();
    return std::find( ways.begin(), ways.end(), place ) != ways.end();
}

BiomeE routePlace( int pos )
{
    const RouteData &d = routeData();
    if ( pos >= MotorwayPos && !d.m_motorways.empty() )
        return d.m_motorways[static_cast<size_t>( pos - MotorwayPos ) % d.m_motorways.size()];
    const int n = static_cast<int>( d.m_route.size() );
    return n ? d.m_route[static_cast<size_t>( ( pos % n + n ) % n )] : BiomeE::MEADOW;
}

const std::vector<int> &motorwaysAt( int pos )
{
    static const std::vector<int> none;
    const auto                   &beside = routeData().m_beside;
    const int                     n = static_cast<int>( beside.size() );
    return n && pos < MotorwayPos ? beside[static_cast<size_t>( ( pos % n + n ) % n )] : none;
}

RouteFork routeFork( int pos )
{
    const auto &nearest = routeData().m_nearest;
    if ( pos >= MotorwayPos && !nearest.empty() )
        pos = nearest[static_cast<size_t>( pos - MotorwayPos ) % nearest.size()];
    const auto &forks = routeData().m_forks;
    if ( forks.empty() ) return {};
    return forks[static_cast<size_t>( ( pos % static_cast<int>( forks.size() ) + static_cast<int>( forks.size() ) ) %
                                      static_cast<int>( forks.size() ) )];
}

RouteFork randomFork( uint64_t seed, int step, int pos, const std::vector<std::string> &done )
{
    const RouteData &d = routeData();
    const int        n = static_cast<int>( d.m_route.size() );
    RouteFork        f;
    if ( n < 3 ) return f;
    auto where = [&]( int i ) { return d.m_where[static_cast<size_t>( routePlace( i ) )].second; };
    auto country = [&]( int i )
    {
        const char *c = biomeDef( routePlace( i ) ).m_country;
        return std::string( c ? c : "" );
    };
    auto fleet = []( const std::string &c )
    { return c.empty() ? -1 : static_cast<int>( countryInfo( c.c_str() ).m_fleet ); };
    // The countries still to go to, each with its places.
    const std::string             here = country( pos );
    std::vector<std::string>      names;
    std::vector<std::vector<int>> placesOf;
    for ( int k = 0; k < n + static_cast<int>( d.m_motorways.size() ); ++k )
    {
        const int         j = k < n ? k : MotorwayPos + k - n;   // the motorways are places like the others here
        const std::string c = country( j );
        if ( c.empty() || c == here || std::find( done.begin(), done.end(), c ) != done.end() ) continue;
        const auto it = std::find( names.begin(), names.end(), c );
        if ( it == names.end() )
        {
            names.push_back( c );
            placesOf.push_back( { j } );
        }
        else
            placesOf[static_cast<size_t>( it - names.begin() )].push_back( j );
    }
    if ( names.empty() ) return f;   // every country been to
    // A country in another part of the world than here and than the other road (any left if none is), a place in it.
    auto pick = [&]( uint64_t salt, int besides )
    {
        const std::string   skip = besides >= 0 ? country( besides ) : std::string();
        const int           avoid = besides >= 0 ? fleet( skip ) : -2;
        std::vector<size_t> far, any;
        for ( size_t k = 0; k < names.size(); ++k )
        {
            if ( names[k] == skip ) continue;
            any.push_back( k );
            const int fl = fleet( names[k] );
            if ( fl != fleet( here ) && fl != avoid ) far.push_back( k );
        }
        const std::vector<size_t> &from = far.empty() ? any : far;
        if ( from.empty() ) return -1;
        const uint64_t          h = hash64( seed * 7919 + static_cast<uint64_t>( step ) * 104729 + salt * 613 );
        const std::vector<int> &in = placesOf[from[h % from.size()]];
        return in[( h >> 24 ) % in.size()];
    };
    f.m_main = pick( 1, -1 );
    f.m_other = pick( 2, f.m_main );
    if ( f.m_other < 0 ) return f;
    float turn = bearing( where( pos ), where( f.m_other ) ) - bearing( where( pos ), where( f.m_main ) );
    while ( turn > 180.0f ) turn -= 360.0f;
    while ( turn <= -180.0f ) turn += 360.0f;
    f.m_otherLeft = turn < 0.0f;
    return f;
}

namespace
{

/**
 * @brief The seas a crossing may lie in, by where they are (data/seas.txt).
 * @return sea biome and a point in it
 */
const std::vector<std::pair<int, GeoPoint>> &seaAnchors()
{
    static DataCache<std::vector<std::pair<int, GeoPoint>>> cache;
    return cache.get(
        []
        {
            std::vector<std::pair<int, GeoPoint>> out;
            for ( const std::string &line : dataLines( dataText( "seas.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, ' ' );
                const int                      id = p.empty() ? -1 : biomeId( p[0] );
                if ( id < 0 || p.size() < 3 )
                {
                    ++g_errors;
                    continue;
                }
                out.push_back(
                    { id, GeoPoint{ std::strtof( p[1].c_str(), nullptr ), std::strtof( p[2].c_str(), nullptr ) } } );
            }
            return out;
        } );
}

/**
 * @brief The landmasses one can drive to from a landmass: itself, and those a chain of data/landlinks.txt joins to it
 *        (a search over the little graph of the links).
 * @param[in] mass  the landmass
 * @return them, itself first
 */
std::vector<std::string> joinedTo( const std::string &mass )
{
    static DataCache<std::vector<std::pair<std::string, std::string>>> cache;
    const auto                                                        &links = cache.get(
        []
        {
            std::vector<std::pair<std::string, std::string>> out;
            for ( const std::string &line : dataLines( dataText( "landlinks.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, ' ' );
                if ( p.size() != 2 )
                {
                    ++g_errors;
                    continue;
                }
                out.emplace_back( p[0], p[1] );
            }
            return out;
        } );
    std::vector<std::string> reached{ mass };
    for ( size_t i = 0; i < reached.size(); ++i )
        for ( const auto &[x, y] : links )
        {
            const std::string *next = x == reached[i] ? &y : y == reached[i] ? &x : nullptr;
            if ( next && std::find( reached.begin(), reached.end(), *next ) == reached.end() )
                reached.push_back( *next );
        }
    return reached;
}

/**
 * @brief The places of the route: where each lies and its landmass.
 * @return them
 */
const std::vector<std::pair<GeoPoint, std::string>> &landPlaces()
{
    static DataCache<std::vector<std::pair<GeoPoint, std::string>>> cache;
    return cache.get(
        []
        {
            std::vector<std::pair<GeoPoint, std::string>> out;
            const RouteData                              &d = routeData();
            for ( BiomeE b : d.m_route )
            {
                const auto       &where = d.m_where[static_cast<size_t>( b )];
                const std::string mass = landmassOf( b );
                if ( where.first && !mass.empty() ) out.emplace_back( where.second, mass );
            }
            return out;
        } );
}

}   // namespace

constexpr float AntarcticLat = -60.0f;    ///< south of this lies Antarctica
constexpr float FlownBeyond = 2500.0f;    ///< a crossing from or to it longer than this is flown (km)

int seaCrossing( BiomeE from, BiomeE to )
{
    const std::string a = landmassOf( from ), b = landmassOf( to );
    if ( a.empty() || b.empty() ) return -1;
    const std::vector<std::string> landA = joinedTo( a ), landB = joinedTo( b );
    if ( std::find( landA.begin(), landA.end(), b ) != landA.end() ) return -1;
    GeoPoint pa, pb;
    if ( !placeLocation( from, pa ) || !placeLocation( to, pb ) ) return -1;
    // To and from Antarctica a long way is flown (the near one, over the Drake Passage, is sailed): between the two
    // places themselves, over one of the seas a plane crosses.
    const bool flown = ( pa.m_lat < AntarcticLat || pb.m_lat < AntarcticLat ) && greatCircle( pa, pb ) > FlownBeyond;
    // Over land as far as it goes: the crossing lies between the nearest places of the two lands, found by turns
    // (Hesse to Madagascar through Africa and over the Mozambique Channel, not under the Red Sea).
    auto nearestOn = [&]( const std::vector<std::string> &land, const GeoPoint &target, GeoPoint &best )
    {
        float km = 1e9f;
        for ( const auto &[at, mass] : landPlaces() )
        {
            if ( std::find( land.begin(), land.end(), mass ) == land.end() ) continue;
            const float d = greatCircle( at, target );
            if ( d < km )
            {
                km = d;
                best = at;
            }
        }
    };
    for ( int turn = 0; turn < 3 && !flown; ++turn )
    {
        nearestOn( landA, pb, pa );
        nearestOn( landB, pa, pb );
    }
    // The sea nearest the middle of the crossing (longitudes taken the short way round).
    float dLon = pb.m_lon - pa.m_lon;
    if ( dLon > 180.0f ) dLon -= 360.0f;
    if ( dLon < -180.0f ) dLon += 360.0f;
    GeoPoint mid{ ( pa.m_lat + pb.m_lat ) * 0.5f, pa.m_lon + dLon * 0.5f };
    if ( mid.m_lon > 180.0f ) mid.m_lon -= 360.0f;
    if ( mid.m_lon < -180.0f ) mid.m_lon += 360.0f;
    int   best = -1;
    float bestKm = 1e9f;
    for ( const auto &[sea, at] : seaAnchors() )
    {
        if ( ( biomeDef( static_cast<BiomeE>( sea ) ).m_crossing == CrossingE::PLANE ) != flown ) continue;
        const float km = greatCircle( mid, at );
        if ( km < bestKm )
        {
            bestKm = km;
            best = sea;
        }
    }
    return best;
}

int routeIndex( BiomeE biome )
{
    const auto  &index = routeData().m_index;
    const size_t i = static_cast<size_t>( biome );
    return i < index.size() ? index[i] : -1;
}

bool placeLocation( BiomeE biome, GeoPoint &where )
{
    const auto  &all = routeData().m_where;
    const size_t i = static_cast<size_t>( biome );
    if ( i >= all.size() || !all[i].first ) return false;
    where = all[i].second;
    return true;
}

int longitudeSector( float lon )
{
    const float wrapped = std::fmod( lon + 180.0f + 360.0f, 360.0f );
    return std::min( LongitudeSectors - 1, static_cast<int>( wrapped / ( 360.0f / LongitudeSectors ) ) );
}

}   // namespace sunstreak
