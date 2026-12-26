/**
 * @file Renderer.h
 * @brief Draws a frame: sky, world, cars, particles and weather into an HDR target, then bloom, the speed blur, tone
 *        mapping and FXAA onto the screen. The HUD is drawn afterwards by the game.
 *
 * Everything is drawn relative to a floating origin at the camera (doubles in, floats out), so a run can go on for
 * thousands of kilometres without jitter.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Car.h"
#include "Critters.h"
#include "Park.h"
#include "FieldWork.h"
#include "Games.h"
#include "Models.h"
#include "Pedestrians.h"
#include "PlateDraw.h"
#include "Particles.h"
#include "Profiler.h"
#include "Traffic.h"
#include "World.h"
#include "Upkeep.h"

#include <raylib.h>

#include <deque>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace sunstreak
{

/** @brief Where the camera is and where it looks. */
struct CameraView
{
    Vec3d   m_pos;                  ///< world position
    Vector3 m_forward{ 0, 0, 1 };   ///< viewing direction
    Vector3 m_up{ 0, 1, 0 };        ///< up (with roll)
    float   m_fovY = 60.0f;         ///< vertical field of view (degrees)
};

/** @brief A car drawn from the player's models: a rival or the ghost. */
struct CarDraw
{
    double m_s = 0;          ///< distance along the road
    float  m_x = 0;          ///< lateral offset
    float  m_yaw = 0;        ///< yaw against the road
    int    m_car = 0;        ///< model
    int    m_paint = 0;      ///< paint
    float  m_alpha = 1.0f;   ///< below 1: a see-through ghost without a shadow
    float  m_lean = 0.0f;    ///< a motorcycle's, rad, positive to the right
    const Mesh *m_mesh = nullptr;   ///< drawn instead of the car's mesh (a ghost's motorcycle)
};

/** @brief A piece of a tyre's mark on the road. */
struct SkidMark
{
    Vec3d   m_a;              ///< where it begins (on the road)
    Vec3d   m_b;              ///< where it ends
    Vector3 m_across{};       ///< half its width, across it
    float   m_born = 0.0f;    ///< when it was laid (game time, seconds)
    Color   m_color{};        ///< its colour: black on asphalt, a rut's in snow, sand or the verge; its alpha how strong
};

/** @brief A lamp that is on: a brake light, an indicator. */
struct GlowDraw
{
    Vec3d m_pos;            ///< where it is
    Color m_color{};        ///< its light
    float m_size = 0.22f;   ///< the glow's radius (m)
    float m_height = 0.0f;  ///< a vehicle's lamp: its height over the road, where a wet road mirrors it (0: no mirror)
};

/** @brief The light a vehicle's headlights throw on the road ahead of it at night. */
struct LightPool
{
    Vec3d   m_pos;        ///< its middle, on the road
    Vector3 m_along{};    ///< half its length, along the vehicle's way
    Vector3 m_across{};   ///< half its width
    float   m_strength = 1.0f;   ///< 0..1
};

/** @brief A flock of birds circling over the land. */
struct FlockDraw
{
    Vec3d m_centre;          ///< the middle of its circles
    float m_radius = 20.0f;  ///< how wide they fly
    int   m_birds = 12;      ///< how many
    Color m_color{};         ///< their colour (gulls white, crows black, vultures brown)
    float m_wings = 0.5f;    ///< a wing's length (m)
    float m_phase = 0.0f;    ///< where in their circles they are
};

/** @brief A patrol car of the police, its light bar flashing or dark. */
struct PoliceDraw
{
    double m_s = 0;        ///< distance along the road
    float  m_x = 0;        ///< lateral offset
    float  m_yaw = 0;      ///< yaw against the road
    int    m_model = 0;    ///< index into Models::m_traffic
    int    m_flash = -1;   ///< -1 dark, 0 the red half lit, 1 the blue half
};

/** @brief A lone model in the scene (the landmark viewer, a crossing). */
struct ScenePiece
{
    const Mesh *m_mesh = nullptr;   ///< the model
    Vec3d       m_pos;              ///< where its origin stands
    float       m_yaw = 0.0f;       ///< turned about the vertical (rad)
    float       m_pitch = 0.0f;     ///< its nose (+z) raised (rad): a train's coach on a gradient
    float       m_scale = 1.0f;     ///< its size
    bool        m_shadow = true;    ///< it casts a shadow (a mark in the air does not)
};

/** @brief Everything one frame shows. */
struct SceneInput
{
    const Track            *m_track = nullptr;       ///< the road
    const World            *m_world = nullptr;       ///< the chunks
    const Models           *m_models = nullptr;      ///< the meshes
    const PlayerCar        *m_player = nullptr;      ///< the player (nullptr: none)
    bool                    m_split = false;         ///< one half of a split screen: a little coarser where it is not seen
    const PlayerCar        *m_other = nullptr;       ///< two players: the other one's vehicle
    int                     m_otherCar = 0;          ///< which it is
    int                     m_otherPaint = 0;        ///< and its paint
    const Models::PlayerMeshes    *m_otherDress = nullptr;  ///< its meshes
    int                     m_car = 0;               ///< the player's car
    int                     m_paint = 0;             ///< and its paint
    const Traffic          *m_traffic = nullptr;     ///< traffic and cones
    const Pedestrians      *m_pedestrians = nullptr; ///< the people on foot
    const Critters         *m_critters = nullptr;    ///< the birds that fly up and the dogs that run along
    const Roamers          *m_roamers = nullptr;     ///< the animals that move about in a national park
    const FieldHands       *m_fieldWork = nullptr;   ///< the machines and people on the fields
    double                  m_workTime = 0.0;        ///< the run's time, by which they drive
    const Players          *m_players = nullptr;     ///< the players of the games beside the villages
    const Particles        *m_particles = nullptr;   ///< smoke, dust, sparks
    Environment             m_env{};                 ///< light and air at the camera
    Surface                 m_surface{};             ///< colours at the camera (neon grid)
    float                   m_time = 0.0f;           ///< seconds since start (animation)
    float                   m_dt = 0.0f;             ///< frame time (weather)
    float                   m_flash = 0.0f;          ///< lightning 0..1
    float                   m_speedBlur = 0.0f;      ///< 0..1 radial blur
    float                   m_aberration = 0.0f;     ///< 0..1 colour fringes (boost)
    float                   m_windStreaks = 0.0f;    ///< 0..1 air streaks at speed
    bool                    m_drawPlayer = true;     ///< false in the bumper view
    bool                    m_saddle = false;        ///< seen from a motorcycle's saddle: its rider is not drawn
    bool                    m_pillion = false;       ///< a passenger rides along on the motorcycle
    bool                    m_greeting = false;      ///< the player greets another motorcyclist
    float                   m_behind = 60.0f;    ///< metres of scenery drawn behind the player (more when looking back)
    std::vector<CarDraw>    m_cars;              ///< rivals and the ghost
    std::vector<PoliceDraw> m_police;            ///< the police
    std::vector<ScenePiece> m_puddles;           ///< the puddles the rain left (m_mesh unused: the models' puddle)
    float                   m_slush = 0.0f;      ///< 0..1 slush on the road (snow)
    int                     m_tideStage = -1;    ///< the stage whose tide the clock runs (-1: none)
    float                   m_tideLevel = -1.5f; ///< how high its water stands over the road (m, Tide.h)
    bool                    m_shadows = true;    ///< real-time sun shadows
    float                   m_lensRain = 0.0f;   ///< 0..1 drops on the lens
    const std::deque<SkidMark> *m_skids = nullptr;   ///< the tyres' marks on the road
    std::vector<GlowDraw>       m_glows;             ///< the brake lights and indicators that are on
    std::vector<LightPool>      m_pools;             ///< the traffic's headlights on the road at night
    std::vector<FlockDraw>      m_flocks;            ///< birds over the land
    float                       m_headFlash = 0.0f;  ///< 0..1 the player flashes the headlights
    float                       m_grime = 0.0f;      ///< 0..1 how dirty the player's car is
    Color                       m_grimeColor{};      ///< the dirt's colour (dust, mud, slush)
    float                       m_splash = 0.0f;     ///< 0..1 splashes behind the player's wheels
    const Mesh                 *m_stickers = nullptr;   ///< the player's stickers, in the vehicle's space
    CarDirt                     m_carDirt;           ///< how dirty the traffic is where the camera is (Upkeep.h)
    float                       m_windowGlow = 0.0f; ///< 0..1 how much the houses' windows are lit (dusk and night)
    float                       m_cloudShadow = 0.0f;   ///< 0..1 how dark the clouds' shadows fall on the land
    float                       m_lifeFair = 1.0f;      ///< 0..1 and of those who are out in fair weather only
    float                       m_lifePresence = 1.0f;  ///< 0..1 how many of the street and village scenes' people are out (lifePresence())
    bool m_showcase = false;                     ///< lone models instead of the world (the landmark viewer, a crossing)
    std::vector<ScenePiece> m_pieces;            ///< those models
    std::vector<Mover>      m_movers;            ///< the moving parts of those (positions are world positions)
    Vec3d                   m_focus;             ///< where the shadows centre then
};

/** @brief The milliseconds a frame may spend building the figures of people newly in view (Renderer::figureMesh). */
constexpr double FigureBudgetMs = 1.5;

/** @brief The renderer. */
class Renderer
{
public:
    /** @brief Compiles the shaders (needs the window). */
    void init();

    /** @brief Frees shaders and targets. */
    void unload();

    /**
     * @brief The GPU time of the render passes.
     * @return the timer
     */
    GpuTimer &gpu() { return m_gpu; }

    /**
     * @brief Adds what the renderer's meshes take to a tally (MemLog.h).
     * @param[in,out] t  the tally
     */
    void memory( struct MemTally &t ) const;

    /**
     * @brief Draws a frame onto the screen (the caller is between BeginDrawing and EndDrawing).
     * @param[in] in           what to show
     * @param[in] cam          from where
     * @param[in] renderScale  3D resolution against the window
     * @param[in] into         the part of the window to draw into (nullptr: all of it)
     * @param[in] seat         whose view it is (two players): what the renderer remembers of a camera is kept apart
     */
    void render( const SceneInput &in, const CameraView &cam, float renderScale, const Rectangle *into = nullptr,
                 int seat = 0 );

private:
    /** @brief A compiled shader and the uniform locations it needs. */
    struct Program
    {
        Shader m_shader{};   ///< the shader
    };

    /**
     * @brief Makes the targets match the window.
     * @param[in] w      window width
     * @param[in] h      window height
     * @param[in] scale  render scale
     */
    void ensureTargets( int w, int h, float scale );

    /** @brief Frees the targets. */
    void unloadTargets();

    /**
     * @brief Renders the shadow map from the sun around the camera.
     * @param[in] in      the frame
     * @param[in] cam     the camera
     * @param[in] origin  the floating origin
     */
    void drawShadows( const SceneInput &in, const CameraView &cam, const Vec3d &origin );

    /**
     * @brief The mesh of a person's figure, built when first wanted: at most FigureBudgetMs of building a frame (a
     *        walker or a player whose figure is not there yet is left out of this frame and appears in a later one, so
     *        that a dozen new looks coming into view together do not make one long frame).
     * @param[in] look  the look
     * @param[in] dist  how far they are along the road (m): it decides how finely they are built
     * @param[in] ride  what they ride or pull (RideNone: they walk)
     * @return the mesh (for the moment another detail or pose of the same person, if there is no time to build it), or
     *         nullptr if nothing of them was built yet
     */
    const Mesh *figureMesh( const Look &look, double dist, uint8_t ride = 0 );

    /**
     * @brief The mesh a vehicle is drawn with.
     * @param[in] vm   the vehicle
     * @param[in] far  from afar, or into the shadow map
     * @return its far mesh if asked for and there is one, else its near one
     */
    static const Mesh &vehicleMesh( const VehicleModel &vm, bool far )
    {
        if ( vm.m_later >= 0 && vm.m_mesh.vaoId == 0 ) uploadLater( vm );
        return far && vm.m_far.vaoId ? vm.m_far : vm.m_mesh;
    }

    /**
     * @brief The mesh of a game's ball (centred on itself), built when first wanted.
     * @param[in] spec  the ball
     * @return the mesh
     */
    const Mesh &ballMesh( const PlayBallSpec &spec );

    /**
     * @brief The mesh of a part of a free dog, built when first wanted.
     * @param[in] coat  the coat (0..3)
     * @param[in] part  0 lying, 1 the front, 2 the rear (dogPart)
     * @return the mesh
     */
    const Mesh &dogMesh( int coat, int part );

    /** @brief A mesh of a roaming animal and what placing it needs. */
    struct RoamMesh
    {
        Mesh  m_mesh{};          ///< on the GPU
        float m_legZ = 0.0f;     ///< where a half's legs hang, ahead of the middle (at scale 1)
        float m_width = 0.5f;    ///< of its shadow (m)
        float m_length = 1.0f;   ///< of its shadow (m)
    };

    /**
     * @brief A roaming animal's mesh, made when first drawn.
     * @param[in] species  data/animals.txt
     * @param[in] part     0 standing, 1 the front, 2 the rear, 3 grazing
     * @return the mesh
     */
    const RoamMesh &roamMesh( const std::string &species, int part );

    /**
     * @brief A machine of the fields, made when first drawn.
     * @param[in] job    the work (its machine, implement, form and country)
     * @param[in] paint  which of its colours
     * @param[in] far    the light model
     * @return the mesh
     */
    const Mesh &machineMesh( const WorkJob &job, int paint, bool far );

    /**
     * @brief A machine's turning reel.
     * @param[in] machine  whose
     * @return the mesh
     */
    const Mesh &reelMesh( MachineE machine );

    /**
     * @brief The turned earth behind a plough, or a gull that follows it.
     * @param[in] width  the strip's width (0: the gull)
     * @return the mesh
     */
    const Mesh &workExtraMesh( float width );

    /**
     * @brief Draws the moving parts of the props near the camera (wind turbines' blades, a pumpjack's beam, wheels).
     * @param[in] in       the frame
     * @param[in] cam      the camera
     * @param[in] origin   the floating origin
     * @param[in] mat      the material to draw with
     * @param[in] shadows  true for the shadow map: the chunks whose shadows the near meshes cast, nearer, no culling
     */
    void drawMovers( const SceneInput &in, const CameraView &cam, const Vec3d &origin, const Material &mat,
                     bool shadows );

    /**
     * @brief Draws the sky into the scene target.
     * @param[in] in   the frame
     * @param[in] cam  the camera
     */
    void drawSky( const SceneInput &in, const CameraView &cam );

    /**
     * @brief Draws the 3D world into the scene target.
     * @param[in] in      the frame
     * @param[in] cam     the camera
     * @param[in] origin  the floating origin
     */
    void drawWorld( const SceneInput &in, const CameraView &cam, const Vec3d &origin );

    /**
     * @brief Draws particles, rain, snow and air streaks.
     * @param[in] in      the frame
     * @param[in] cam     the camera
     * @param[in] origin  the floating origin
     */
    void drawParticles( const SceneInput &in, const CameraView &cam, const Vec3d &origin );

    /**
     * @brief Bloom, composite and FXAA onto the screen.
     * @param[in] in  the frame
     */
    void post( const SceneInput &in );

    /**
     * @brief Draws a texture over a whole target with the current shader (flipping a render texture upright).
     * @param[in] tex  the source
     * @param[in] w    destination width
     * @param[in] h    destination height
     */
    static void blit( const Texture2D &tex, int w, int h );

    /**
     * @brief Draws one mesh at many places with the world shader: instanced from three on (cones, puddles, shadows).
     * @param[in] mesh        the mesh
     * @param[in] transforms  where (relative to the floating origin)
     */
    void drawMany( const Mesh &mesh, const std::vector<Matrix> &transforms );

    Program  m_world;                 ///< lit world
    Program m_ground;   ///< the world's shader without the leaves' cut-outs, for road and land
    Program  m_sky;                   ///< sky
    Program  m_particle;              ///< sprites
    Program  m_bright;                ///< bloom bright pass
    Program  m_blur;                  ///< bloom blur
    Program  m_composite;             ///< tone mapping and effects
    Program  m_fxaa;                  ///< anti-aliasing
    Program  m_depth;                 ///< shadow pass
    Program  m_mirror;                ///< reflections on the wet road and in puddles
    GpuTimer m_gpu;                   ///< GPU time per pass
    /** @brief A person's figure on the GPU. */
    struct Figure
    {
        Mesh     m_mesh{};     ///< the mesh
        uint32_t m_used = 0;   ///< the frame it was last drawn in (m_figureFrame)
    };
    std::unordered_map<uint64_t, Figure> m_figures;    ///< the figures of the people on foot, one per look, made as drawn
    uint32_t m_figureFrame = 0;       ///< counts the frames, to tell which figures are out of use
    PlateCache m_plateCache;          ///< the number plates of the vehicles in view
    int        m_plateYear = 2026;    ///< the computer's year, for the inspection discs
    double   m_figureMs = 0.0;        ///< milliseconds this frame has spent building figures (figureMesh)
    std::unordered_map<uint64_t, Mesh> m_ballMeshes;   ///< the balls of the games, one per colour and size, made as drawn
    std::unordered_map<uint64_t, Mesh> m_dogMeshes;    ///< the parts of the free dogs, one per coat and part, made as drawn
    std::map<std::pair<std::string, int>, RoamMesh> m_roamMeshes;   ///< the roaming animals, per species and part
    std::unordered_map<uint64_t, Mesh> m_workMeshes;   ///< the machines, the turned earth and the gulls of the fields
    std::unordered_map<uint64_t, Mesh> m_keyedParts;   ///< moving parts painted with a prop's key colours, made as drawn
    float    m_windTime = 0.0f;       ///< seconds of wind: runs faster in a storm (what the wind drives turns by it)
    Material m_material{};            ///< carries the world shader
    Material m_groundMaterial{};   ///< m_material with the ground's shader
    int      m_instanceAttrib = -1;   ///< the world shader's instanceTransform attribute
    Material m_depthMaterial{};       ///< carries the depth shader

    RenderTexture2D m_shadowMap{};             ///< depth from the sun
    RenderTexture2D m_shadowSmall{};           ///< and a smaller one for the halves of a split screen

    /** @brief What is remembered of the second player's camera while the first one's is drawn, and the other way round. */
    struct ViewState
    {
        std::vector<Vector3> m_drops;                 ///< m_drops
        std::vector<Vector3> m_streaks;               ///< m_streaks
        std::vector<Vector3> m_shafts;                ///< m_shafts
        Vec3d                m_lastCam;               ///< m_lastCam
        Vector3              m_camVel{};              ///< m_camVel
        bool                 m_haveLastCam = false;   ///< m_haveLastCam
    };
    ViewState m_secondView;          ///< the other view's
    Vector2   m_screenAt{};          ///< where on the window the picture goes
    double    m_lodCut = 0.0;        ///< split screen: scenery changes to its far form so much nearer (m)
    double    m_figureScale = 1.0;   ///< and figures count as so much farther

    /**
     * @brief Trades what is remembered of the camera with the other view's.
     */
    void swapView();
    Matrix          m_lightVP{};               ///< the sun's view and projection
    float           m_shadowStrength = 0.0f;   ///< 0 no shadows this frame
    Vector2         m_sunUv{};                 ///< the sun on screen (texture coordinates)
    float           m_flare = 0.0f;            ///< lens flare strength this frame

    RenderTexture2D m_scene{};       ///< HDR scene with depth
    RenderTexture2D m_bloomA{};      ///< 1/4 resolution
    RenderTexture2D m_bloomB{};      ///< 1/4 resolution, ping-pong
    RenderTexture2D m_bloomC{};      ///< 1/8 resolution
    RenderTexture2D m_bloomD{};      ///< 1/8 resolution, ping-pong
    RenderTexture2D m_ldr{};         ///< tone-mapped picture
    RenderTexture2D m_mirrored{};    ///< the HDR scene with its reflections
    int             m_targetW = 0;   ///< scene target width
    int             m_targetH = 0;   ///< scene target height
    int             m_screenW = 0;   ///< window width the targets were made for
    int             m_screenH = 0;   ///< window height

    std::vector<Vector3> m_drops;                 ///< rain or snow, relative to the camera
    std::vector<Vector3> m_streaks;               ///< air streaks, relative to the camera
    std::vector<Vector3> m_shafts;                ///< light shafts under the sea (their feet), relative to the camera
    Vec3d                m_lastCam;               ///< the camera last frame
    Vector3              m_camVel{};              ///< camera velocity (m/s)
    bool                 m_haveLastCam = false;   ///< m_lastCam is valid
};

}   // namespace sunstreak
