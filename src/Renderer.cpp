/**
 * @file Renderer.cpp
 * @brief The frame: sky, world, particles, weather and post-processing.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "Tide.h"

#include "FarmPlace.h"
#include "Air.h"
#include "Animals.h"
#include "Festival.h"
#include "Life.h"
#include "Pavement.h"
#include "Peaks.h"
#include "Riders.h"
#include "Sled.h"

#include "Shaders.h"

#include <ctime>
#include <rlgl.h>

namespace sunstreak
{

namespace
{

constexpr float Bend = 2.2e-5f;          ///< how fast the ground drops with distance (1/m)
constexpr int   DropCount = 1600;        ///< rain drops or snowflakes around the camera
constexpr int   StreakCount = 90;        ///< air streaks around the camera
constexpr int   ShaftCount = 16;         ///< light shafts round the camera under the sea
constexpr float NearPlane = 0.3f;        ///< near clip (m)
constexpr float FarPlane = 2600.0f;      ///< far clip (m)
constexpr int   ShadowSize = 2048;       ///< shadow map resolution
constexpr float ShadowExtent = 160.0f;   ///< the shadow map's side (m)
constexpr int   ShadowSlot = 10;         ///< texture unit of the shadow map
constexpr double CarFar = 45.0;          ///< beyond this a vehicle is drawn with its far mesh
constexpr double PlateNear = 60.0;       ///< beyond this a number plate is bars, not letters
constexpr double FigureClose = 11.0;     ///< within this a person is drawn with all of their shape
constexpr double FigureNear = 35.0;      ///< and up to here still round

/**
 * @brief A render target, optionally half-float and with depth.
 * @param[in] w      width
 * @param[in] h      height
 * @param[in] hdr    half-float colour
 * @param[in] depth  with a depth buffer
 * @return the target
 */
RenderTexture2D loadTarget( int w, int h, bool hdr, bool depth )
{
    RenderTexture2D t = { 0 };
    t.id = rlLoadFramebuffer();
    rlEnableFramebuffer( t.id );
    const int format = hdr ? PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.id = rlLoadTexture( nullptr, w, h, format, 1 );
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = format;
    t.texture.mipmaps = 1;
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    if ( depth )
    {
        t.depth.id = rlLoadTextureDepth( w, h, false );   // a texture: the post pass reads the distances
        t.depth.width = w;
        t.depth.height = h;
        t.depth.format = 19;
        t.depth.mipmaps = 1;
        rlFramebufferAttach( t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
    }
    if ( !rlFramebufferComplete( t.id ) ) TraceLog( LOG_WARNING, "render target %dx%d is incomplete", w, h );
    rlDisableFramebuffer();
    SetTextureFilter( t.texture, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( t.texture, TEXTURE_WRAP_CLAMP );
    return t;
}

/** @brief The places of the uniforms asked for so far, by shader and name: the driver is asked once for each. */
std::unordered_map<uint64_t, int> g_uniforms;

/**
 * @brief A uniform's place. Asking the driver by name at every call cost the processor time in every frame.
 * @param[in] s     the shader
 * @param[in] name  the uniform, a string literal (its address is the key)
 * @return the place (-1 if unused)
 */
int uniformAt( const Shader &s, const char *name )
{
    // An address fits in 48 bits, a shader's number above it.
    const uint64_t key = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( name ) ) ^
                         ( static_cast<uint64_t>( s.id ) << 48 );
    const auto found = g_uniforms.find( key );
    if ( found != g_uniforms.end() ) return found->second;
    const int place = GetShaderLocation( s, name );
    g_uniforms.emplace( key, place );
    return place;
}

/**
 * @brief Sets a float uniform.
 * @param[in] s     the shader
 * @param[in] name  the uniform
 * @param[in] v     the value
 */
void setF( const Shader &s, const char *name, float v )
{
    SetShaderValue( s, uniformAt( s, name ), &v, SHADER_UNIFORM_FLOAT );
}

/**
 * @brief Sets a vec2 uniform.
 * @param[in] s     the shader
 * @param[in] name  the uniform
 * @param[in] x     first component
 * @param[in] y     second component
 */
void setV2( const Shader &s, const char *name, float x, float y )
{
    const float v[2] = { x, y };
    SetShaderValue( s, uniformAt( s, name ), v, SHADER_UNIFORM_VEC2 );
}

/**
 * @brief Sets how the player's car is splashed behind its wheels (all zero: not at all).
 * @param[in] s       the shader
 * @param[in] amount  0..1
 * @param[in] front   the front axle (the vehicle's own z)
 * @param[in] rear    the rear axle
 * @param[in] half    the half width (0: no flanks)
 */
void setSplash( const Shader &s, float amount, float front, float rear, float half )
{
    const float v[4] = { amount, front, rear, half };
    SetShaderValue( s, uniformAt( s, "splash" ), v, SHADER_UNIFORM_VEC4 );
}

/**
 * @brief Sets a vec3 uniform.
 * @param[in] s     the shader
 * @param[in] name  the uniform
 * @param[in] v     the value
 */
void setV3( const Shader &s, const char *name, Vector3 v )
{
    SetShaderValue( s, uniformAt( s, name ), &v, SHADER_UNIFORM_VEC3 );
}

/**
 * @brief The direction to the sun.
 * @param[in] env  the environment
 * @return a unit vector
 */
Vector3 sunDirection( const Environment &env )
{
    const float e = env.m_sunElevation * DEG2RAD, a = env.m_sunAzimuth * DEG2RAD;
    return Vector3{ -std::sin( a ) * std::cos( e ), std::sin( e ), std::cos( a ) * std::cos( e ) };
}

/**
 * @brief A model matrix from a pose.
 * @param[in] p       the pose
 * @param[in] origin  the floating origin
 * @return the matrix
 */
Matrix poseMatrix( const Pose &p, const Vec3d &origin )
{
    return basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( p.m_pos, origin ) );
}

/** @brief The first of the figure numbers (figureMesh) of riders off their two-wheelers. */
constexpr uint8_t FigureThrown = 16;

/** @brief How many poses such a rider has (RiderPoseE). */
constexpr int FigurePoses = static_cast<int>( RiderPoseE::SHAKE ) + 1;

/**
 * @brief The model matrix of a traffic vehicle: its pose, and for a two-wheeler its lean or its fall.
 * @param[in] c       the vehicle
 * @param[in] p       its pose
 * @param[in] origin  where the view is measured from
 * @return the matrix
 */
Matrix leanMatrix( const TrafficCar &c, const Pose &p, const Vec3d &origin )
{
    if ( c.m_roll == 0.0f ) return poseMatrix( p, origin );
    // About the line where the tyres touch the road, raised so that what lies flat lies on it.
    const Matrix roll = MatrixMultiply( MatrixRotateZ( c.m_roll ),
                                        MatrixTranslate( 0.0f, 0.2f * std::abs( std::sin( c.m_roll ) ), 0.0f ) );
    return MatrixMultiply( roll, poseMatrix( p, origin ) );
}

/**
 * @brief Draws the snowmobile: the body as it leans, the handlebar, the skis on their springs (they stay on the snow
 *        while the body leans, and dip and rise over it), the track's lugs running round and the rider hanging into
 *        the bend.
 * @param[in] b       its meshes
 * @param[in] pc      how it is ridden
 * @param[in] body    the machine's matrix
 * @param[in] saddle  seen from the saddle
 * @param[in] mat     the material
 */
void drawSled( const BikeMeshes &b, const PlayerCar &pc, const Matrix &body, bool saddle, const Material &mat )
{
    const auto draw = [&]( const Mesh &m, const Matrix &at )
    {
        if ( m.vertexCount ) DrawMesh( m, mat, at );
    };
    const float slow = 1.0f - smoothstepf( 1.0f, 25.0f, pc.m_speed );
    const float steer = -pc.m_steer * ( 0.08f + 0.3f * slow );
    const Vector3 axis{ 0.0f, std::cos( b.m_rake ), -std::sin( b.m_rake ) };
    const Matrix  bars = MatrixMultiply(
        MatrixMultiply( MatrixTranslate( -b.m_steerAt.x, -b.m_steerAt.y, -b.m_steerAt.z ), MatrixRotate( axis, steer ) ),
        MatrixTranslate( b.m_steerAt.x, b.m_steerAt.y, b.m_steerAt.z ) );
    draw( b.m_frame, body );
    draw( b.m_front, MatrixMultiply( bars, body ) );
    draw( b.m_belt[std::clamp( static_cast<int>( pc.m_belt * 4.0f ), 0, 3 )], body );
    const float ripple = static_cast<float>( std::fmod( pc.m_s, 1000.0 ) );
    const float rough = ( 0.012f + 0.035f * pc.m_offroad ) * std::min( 1.0f, pc.m_speed / 20.0f ) * ( pc.m_airborne ? 0.0f : 1.0f );
    for ( int i = 0; i < 2; ++i )
    {
        const Vector3 at = b.m_axle[i];
        // (+x is the left: leaning right lifts it, and the spring lets that ski down again.)
        const float down = std::sin( pc.m_lean ) * at.x;
        const float jolt = rough * std::sin( ripple * 2.9f + static_cast<float>( i ) * 2.3f );
        const float hang = pc.m_airborne ? -0.07f : 0.0f;
        const Matrix m = MatrixMultiply( MatrixRotateY( steer * 0.8f ),
                                         MatrixTranslate( at.x, at.y - clampf( down, -0.12f, 0.12f ) + jolt + hang, at.z ) );
        draw( b.m_wheel[i], MatrixMultiply( m, body ) );
    }
    if ( saddle || pc.fallen() ) return;
    // Hips out to the inside of the bend, the body over them (+x is the left, a positive lean the right).
    const float in = clampf( pc.m_lean / SledLean, -1.0f, 1.0f );
    Matrix      rider = MatrixMultiply( MatrixTranslate( 0.0f, -0.9f, 0.0f ), MatrixRotateZ( 0.14f * in ) );
    rider = MatrixMultiply( rider, MatrixTranslate( -0.09f * in, 0.9f, 0.0f ) );
    draw( b.m_rider, MatrixMultiply( rider, body ) );
}

/**
 * @brief Draws the player's motorcycle piece by piece: the frame with its rider as it leans, the front turned by the
 *        handlebar, the wheels rolling. While the rider is off it, and seen from the saddle, nobody sits on it.
 * @param[in] b        its meshes
 * @param[in] pc       how it is ridden
 * @param[in] body     the machine's matrix
 * @param[in] saddle   seen from the saddle
 * @param[in] pillion  a passenger rides along
 * @param[in] greeting the rider greets another motorcyclist
 * @param[in] mat      the material
 */
void drawBike( const BikeMeshes &b, const PlayerCar &pc, const Matrix &body, bool saddle, bool pillion,
               bool greeting, const Material &mat )
{
    // Just back in the saddle it blinks.
    if ( std::fmod( pc.m_grace, 0.24f ) > 0.14f ) return;
    if ( b.m_sled )
    {
        drawSled( b, pc, body, saddle, mat );
        return;
    }
    const auto draw = [&]( const Mesh &m, const Matrix &at )
    {
        if ( m.vertexCount ) DrawMesh( m, mat, at );
    };
    // The handlebar: far at walking pace, hardly at all at speed, and it shakes on loose ground.
    const float wobble = pc.m_wobble * 0.09f * std::sin( static_cast<float>( std::fmod( pc.m_s, 1000.0 ) ) * 2.4f );
    const float steer = -pc.m_steer * ( 0.04f + 0.4f * ( 1.0f - smoothstepf( 1.0f, 18.0f, pc.m_speed ) ) ) + wobble;
    const Vector3 axis{ 0.0f, std::cos( b.m_rake ), -std::sin( b.m_rake ) };
    const Matrix  turned = MatrixMultiply(
        MatrixMultiply( MatrixTranslate( -b.m_steerAt.x, -b.m_steerAt.y, -b.m_steerAt.z ), MatrixRotate( axis, steer ) ),
        MatrixTranslate( b.m_steerAt.x, b.m_steerAt.y, b.m_steerAt.z ) );
    draw( b.m_frame, body );
    draw( b.m_front, MatrixMultiply( turned, body ) );
    for ( int i = 0; i < 2; ++i )
    {
        const float r = std::max( 0.1f, b.m_axle[i].y );
        const float roll = static_cast<float>( std::fmod( pc.m_s, static_cast<double>( Tau * r ) ) ) / r;
        Matrix      m = MatrixMultiply( MatrixRotateX( roll ),
                                        MatrixTranslate( b.m_axle[i].x, b.m_axle[i].y, b.m_axle[i].z ) );
        if ( i == 0 ) m = MatrixMultiply( m, turned );
        draw( b.m_wheel[i], MatrixMultiply( m, body ) );
    }
    if ( saddle || pc.fallen() ) return;
    draw( greeting && b.m_greeting.vertexCount ? b.m_greeting : b.m_rider, body );
    if ( pillion ) draw( b.m_pillion, body );
}

/**
 * @brief One camera-facing or ribbon quad into raylib's batch.
 * @param[in] a     corner
 * @param[in] b     corner
 * @param[in] c     corner
 * @param[in] d     corner
 * @param[in] col   colour
 */
void quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
{
    rlCheckRenderBatchLimit( 4 );
    rlColor4ub( col.r, col.g, col.b, col.a );
    rlTexCoord2f( 0.0f, 0.0f );
    rlVertex3f( a.x, a.y, a.z );
    rlTexCoord2f( 0.0f, 1.0f );
    rlVertex3f( b.x, b.y, b.z );
    rlTexCoord2f( 1.0f, 1.0f );
    rlVertex3f( c.x, c.y, c.z );
    rlTexCoord2f( 1.0f, 0.0f );
    rlVertex3f( d.x, d.y, d.z );
}

/**
 * @brief Draws a quad whose first two corners have one colour and the last two another (a gradient along it).
 * @param[in] a     first corner
 * @param[in] b     second corner
 * @param[in] c     third corner
 * @param[in] d     fourth corner
 * @param[in] colA  colour at a and b
 * @param[in] colC  colour at c and d
 */
void quad2( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color colA, Color colC )
{
    rlCheckRenderBatchLimit( 4 );
    rlColor4ub( colA.r, colA.g, colA.b, colA.a );
    rlTexCoord2f( 0.0f, 0.0f );
    rlVertex3f( a.x, a.y, a.z );
    rlTexCoord2f( 0.0f, 1.0f );
    rlVertex3f( b.x, b.y, b.z );
    rlColor4ub( colC.r, colC.g, colC.b, colC.a );
    rlTexCoord2f( 1.0f, 1.0f );
    rlVertex3f( c.x, c.y, c.z );
    rlTexCoord2f( 1.0f, 0.0f );
    rlVertex3f( d.x, d.y, d.z );
}

/**
 * @brief How solid a vehicle is drawn that comes between the eye and the player's own car: one close behind would fill the
 *        picture of the camera that follows the car, so it turns see-through.
 * @param[in] p         where it stands
 * @param[in] width     its width (m)
 * @param[in] length    its length (m)
 * @param[in] height    its height (m)
 * @param[in] eye       the camera
 * @param[in] own       where the player's car stands
 * @param[in] ownWidth  its width (m)
 * @return 1 for solid, down to 0.2 right in the line of sight
 */
float solidBeforeEye( const Pose &p, float width, float length, float height, const Vec3d &eye, const Pose &own,
                      float ownWidth )
{
    // Everything in the vehicle's own space: to its left, up, ahead.
    const auto local = [&]( const Vector3 &v )
    { return Vector3{ Vector3DotProduct( v, p.m_left ), Vector3DotProduct( v, p.m_up ), Vector3DotProduct( v, p.m_forward ) }; };
    const Vector3 from = local( relativeTo( eye, p.m_pos ) ), to = local( relativeTo( own.m_pos, p.m_pos ) );
    if ( Vector3Distance( from, to ) > 13.0f ) return 1.0f;   // not a camera that follows the car
    for ( int step = 0; step < 5; ++step )
    {
        const float grow = 0.05f + 0.16f * static_cast<float>( step );
        const float half[3] = { 0.5f * width + grow, height + grow, 0.5f * length + grow };
        for ( const float side : { -0.45f, 0.0f, 0.45f } )
        {
            const Vector3 across = local( Vector3Scale( own.m_left, side * ownWidth ) );
            const float   a[3] = { from.x, from.y, from.z };
            const float   d[3] = { to.x + across.x - from.x, to.y + 0.4f - from.y, to.z + across.z - from.z };
            float         in = 0.0f, out = 1.0f;
            for ( int axis = 0; axis < 3; ++axis )
            {
                const float low = axis == 1 ? 0.0f : -half[axis];
                if ( std::abs( d[axis] ) < 1e-5f )
                {
                    if ( a[axis] < low || a[axis] > half[axis] ) out = -1.0f;
                    continue;
                }
                const float one = ( low - a[axis] ) / d[axis], two = ( half[axis] - a[axis] ) / d[axis];
                in = std::max( in, std::min( one, two ) );
                out = std::min( out, std::max( one, two ) );
            }
            if ( in <= out ) return 0.2f + 0.16f * static_cast<float>( step );
        }
    }
    return 1.0f;
}

/**
 * @brief Whether a distance lies in a tunnel.
 * @param[in] track  the road
 * @param[in] s      the distance
 * @return 1 inside, 0 outside
 */
float inTunnel( const Track &track, double s )
{
    const Segment &seg = track.segment( static_cast<long>( s / SegmentLength ) );
    return ( seg.m_flags & SEG_TUNNEL ) ? 1.0f : seg.m_gallery != 0 ? 0.5f : 0.0f;
}

/**
 * @brief Sets the sky shader's mountain on the horizon: its outline, its place and its colours in this light.
 * @param[in] s  the sky shader
 * @param[in] e  light and air
 */
void peakUniforms( const Shader &s, const Environment &e )
{
    const HorizonPeak &p = e.m_peak;
    const float        show = p.m_shape == PeakShapeE::NONE ? 0.0f : e.m_peakShow;
    const float        place[4] = { e.m_peakAzimuth, p.m_halfWidth * DEG2RAD, p.m_height * DEG2RAD, show };
    SetShaderValue( s, uniformAt( s, "peak" ), place, SHADER_UNIFORM_VEC4 );
    if ( show <= 0.0f ) return;
    SetShaderValueV( s, uniformAt( s, "peakKnot" ), peakKnots( p.m_shape ).data(), SHADER_UNIFORM_VEC2,
                     static_cast<int>( PeakKnotCount ) );
    // At night rock and snow take after the ranges, dark against the sky; the snow keeps a little of the moonlight.
    const float   dark = clampf( e.m_stars, 0.0f, 1.0f );
    const Vector3 range = linearRgb( e.m_mountainFar );
    setV3( s, "peakRock", Vector3Lerp( linearRgb( p.m_rock ), Vector3Scale( range, 0.8f ), dark ) );
    setV3( s, "peakSnow", Vector3Lerp( linearRgb( p.m_snow ), Vector3Add( Vector3Scale( range, 2.0f ), { 0.02f, 0.03f, 0.05f } ), dark ) );
    setV3( s, "peakLook", { p.m_snowLine, p.m_smoke ? 1.0f : 0.0f, e.m_peakDuck } );
}

}   // namespace

void Renderer::drawMany( const Mesh &mesh, const std::vector<Matrix> &transforms )
{
    if ( !mesh.vertexCount || transforms.empty() ) return;
    if ( transforms.size() < 3 || m_instanceAttrib < 0 )
    {
        for ( const Matrix &m : transforms ) DrawMesh( mesh, m_material, m );
        return;
    }
    // raylib 5.5 feeds the instances to the attribute in the model matrix's slot, which otherwise holds the uniform.
    int      &slot = m_material.shader.locs[SHADER_LOC_MATRIX_MODEL];
    const int uniform = slot;
    slot = m_instanceAttrib;
    setF( m_world.m_shader, "instanced", 1.0f );
    DrawMeshInstanced( mesh, m_material, transforms.data(), static_cast<int>( transforms.size() ) );
    setF( m_world.m_shader, "instanced", 0.0f );
    slot = uniform;
}

void Renderer::init()
{
    const std::time_t now = std::time( nullptr );
    if ( const std::tm *date = std::localtime( &now ) ) m_plateYear = 1900 + date->tm_year;
    m_gpu.init();
    g_uniforms.clear();   // the numbers of unloaded shaders are used again
    // The world's shader twice: with the leaves' cut-outs for what stands, and without any discard for road and land, so
    // that the depth test can still reject their hidden pixels early.
    const std::string worldFs = std::string( shaders::WorldFs ) + PavingGlsl;
    std::string       leafyFs = worldFs;
    leafyFs.insert( leafyFs.find( '\n' ) + 1, "#define LEAVES 1\n" );
    m_world.m_shader = LoadShaderFromMemory( shaders::WorldVs, leafyFs.c_str() );
    m_ground.m_shader = LoadShaderFromMemory( shaders::WorldVs, worldFs.c_str() );
    m_sky.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::SkyFs );
    m_particle.m_shader = LoadShaderFromMemory( shaders::ParticleVs, shaders::ParticleFs );
    m_bright.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::BrightFs );
    m_blur.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::BlurFs );
    m_composite.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::CompositeFs );
    m_fxaa.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::FxaaFs );
    m_depth.m_shader = LoadShaderFromMemory( shaders::DepthVs, shaders::DepthFs );
    m_mirror.m_shader = LoadShaderFromMemory( shaders::ScreenVs, shaders::MirrorFs );
    m_instanceAttrib = GetShaderLocationAttrib( m_world.m_shader, "instanceTransform" );
    m_material = LoadMaterialDefault();
    m_material.shader = m_world.m_shader;
    m_groundMaterial = m_material;
    m_groundMaterial.shader = m_ground.m_shader;
    m_depthMaterial = LoadMaterialDefault();
    m_depthMaterial.shader = m_depth.m_shader;
    // A depth-only target for the sun's view, and half as fine a one for split screens.
    for ( RenderTexture2D *map : { &m_shadowMap, &m_shadowSmall } )
    {
        const int size = map == &m_shadowMap ? ShadowSize : ShadowSize / 2;
        map->id = rlLoadFramebuffer();
        map->texture.width = size;
        map->texture.height = size;
        map->depth.id = rlLoadTextureDepth( size, size, false );
        map->depth.width = size;
        map->depth.height = size;
        map->depth.format = 19;
        map->depth.mipmaps = 1;
        rlFramebufferAttach( map->id, map->depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        if ( !rlFramebufferComplete( map->id ) ) TraceLog( LOG_WARNING, "shadow map framebuffer incomplete" );
        rlDisableFramebuffer();
    }
    Rng r( 77 );
    m_drops.resize( DropCount );
    for ( Vector3 &d : m_drops ) d = Vector3{ r.range( -30, 30 ), r.range( -6, 16 ), r.range( -12, 48 ) };
    m_streaks.resize( StreakCount );
    for ( Vector3 &d : m_streaks ) d = Vector3{ r.range( -12, 12 ), r.range( -1.5f, 4.0f ), r.range( -20, 60 ) };
    m_shafts.resize( ShaftCount );
    for ( Vector3 &d : m_shafts ) d = Vector3{ r.range( -45, 45 ), -3.0f, r.range( -40, 100 ) };
}

void Renderer::unloadTargets()
{
    for ( RenderTexture2D *t : { &m_scene, &m_bloomA, &m_bloomB, &m_bloomC, &m_bloomD, &m_ldr, &m_mirrored } )
    {
        if ( t->id ) UnloadRenderTexture( *t );
        *t = RenderTexture2D{};
    }
}

void Renderer::unload()
{
    unloadTargets();
    for ( auto &[key, mesh] : m_keyedParts ) UnloadMesh( mesh );
    m_keyedParts.clear();
    for ( auto &[key, figure] : m_figures ) UnloadMesh( figure.m_mesh );
    m_figures.clear();
    m_plateCache.clear();
    for ( auto &[key, mesh] : m_dogMeshes ) UnloadMesh( mesh );
    m_dogMeshes.clear();
    for ( auto &[key, roam] : m_roamMeshes ) UnloadMesh( roam.m_mesh );
    m_roamMeshes.clear();
    for ( auto &[key, mesh] : m_workMeshes ) UnloadMesh( mesh );
    m_workMeshes.clear();
    for ( auto &[key, mesh] : m_ballMeshes ) UnloadMesh( mesh );
    m_ballMeshes.clear();
    for ( Program *p :
          { &m_world, &m_ground, &m_sky, &m_particle, &m_bright, &m_blur, &m_composite, &m_fxaa, &m_depth, &m_mirror } )
        UnloadShader( p->m_shader );
    MemFree( m_material.maps );
    m_material.maps = nullptr;
    MemFree( m_depthMaterial.maps );
    m_depthMaterial.maps = nullptr;
    for ( const RenderTexture2D *map : { &m_shadowMap, &m_shadowSmall } )
    {
        rlUnloadTexture( map->depth.id );
        rlUnloadFramebuffer( map->id );
    }
}

void Renderer::ensureTargets( int w, int h, float scale )
{
    const int tw = std::max( 64, static_cast<int>( static_cast<float>( w ) * scale ) );
    const int th = std::max( 64, static_cast<int>( static_cast<float>( h ) * scale ) );
    if ( tw == m_targetW && th == m_targetH && w == m_screenW && h == m_screenH && m_scene.id ) return;
    unloadTargets();
    m_targetW = tw;
    m_targetH = th;
    m_screenW = w;
    m_screenH = h;
    m_scene = loadTarget( tw, th, true, true );
    m_bloomA = loadTarget( std::max( 16, tw / 4 ), std::max( 16, th / 4 ), true, false );
    m_bloomB = loadTarget( std::max( 16, tw / 4 ), std::max( 16, th / 4 ), true, false );
    m_bloomC = loadTarget( std::max( 8, tw / 8 ), std::max( 8, th / 8 ), true, false );
    m_bloomD = loadTarget( std::max( 8, tw / 8 ), std::max( 8, th / 8 ), true, false );
    m_ldr = loadTarget( tw, th, false, false );
    m_mirrored = loadTarget( tw, th, true, false );
}

void Renderer::blit( const Texture2D &tex, int w, int h )
{
    DrawTexturePro( tex, Rectangle{ 0, 0, static_cast<float>( tex.width ), -static_cast<float>( tex.height ) },
                    Rectangle{ 0, 0, static_cast<float>( w ), static_cast<float>( h ) }, Vector2{ 0, 0 }, 0.0f, WHITE );
}

void Renderer::swapView()
{
    using std::swap;
    swap( m_drops, m_secondView.m_drops );
    swap( m_streaks, m_secondView.m_streaks );
    swap( m_shafts, m_secondView.m_shafts );
    swap( m_lastCam, m_secondView.m_lastCam );
    swap( m_camVel, m_secondView.m_camVel );
    swap( m_haveLastCam, m_secondView.m_haveLastCam );
}

void Renderer::render( const SceneInput &in, const CameraView &cam, float renderScale, const Rectangle *into, int seat )
{
    m_screenAt = into ? Vector2{ into->x, into->y } : Vector2{ 0.0f, 0.0f };
    ensureTargets( into ? static_cast<int>( into->width ) : GetScreenWidth(),
                   into ? static_cast<int>( into->height ) : GetScreenHeight(), renderScale );
    m_lodCut = in.m_split ? 0.2 * LodDistance : 0.0;
    m_figureScale = in.m_split ? 1.5 : 1.0;
    if ( seat == 1 )
    {
        if ( m_secondView.m_drops.empty() )
        {
            m_secondView.m_drops = m_drops;
            m_secondView.m_streaks = m_streaks;
            m_secondView.m_shafts = m_shafts;
        }
        swapView();
    }
    m_gpu.mark( GpuTimer::START );

    // Camera motion for the weather, which lives in the camera's neighbourhood.
    Vector3 delta{};
    if ( m_haveLastCam )
    {
        delta = relativeTo( cam.m_pos, m_lastCam );
        if ( Vector3Length( delta ) > 60.0f ) delta = Vector3{};
    }
    m_camVel = in.m_dt > 0.0f ? Vector3Scale( delta, 1.0f / in.m_dt ) : Vector3{};
    m_lastCam = cam.m_pos;
    m_haveLastCam = true;
    const Vector3 flatFwd = Vector3Normalize( Vector3{ cam.m_forward.x, 0.0f, cam.m_forward.z } );
    const Vector3 boxCenter = Vector3Scale( flatFwd, 18.0f );
    for ( size_t i = 0; i < m_drops.size(); ++i )
    {
        Vector3 &d = m_drops[i];
        d = Vector3Subtract( d, delta );
        if ( in.m_env.m_underwater > 0.3f )
        {   // Under the sea: every fourth a bubble rising, the rest the sea's snow drifting down.
            const float fi = static_cast<float>( i );
            if ( i % 4 == 0 )
            {
                d.y += ( 1.3f + 0.5f * std::sin( fi * 1.7f ) ) * in.m_dt;
                d.x += std::sin( in.m_time * 3.0f + fi ) * 0.35f * in.m_dt;
            }
            else
            {
                d.y -= 0.25f * in.m_dt;
                d.x += std::sin( in.m_time * 0.6f + fi * 0.7f ) * 0.3f * in.m_dt;
            }
        }
        else if ( std::max( { in.m_env.m_leaves, in.m_env.m_petals, in.m_env.m_confetti } ) >
                  std::max( in.m_env.m_rain, in.m_env.m_snow ) )
        {   // Leaves and petals: drifting down, swaying.
            const float fi = static_cast<float>( i );
            d.y -= ( 0.9f + 0.4f * std::sin( fi * 2.3f ) ) * in.m_dt;
            d.x += std::sin( in.m_time * 1.7f + fi ) * 1.1f * in.m_dt;
            d.z += std::cos( in.m_time * 1.3f + fi * 0.7f ) * 0.6f * in.m_dt;
        }
        else if ( in.m_env.m_dust > std::max( in.m_env.m_rain, in.m_env.m_snow ) )
        {   // Sand driven across the road by the wind.
            d.x += ( 13.0f + 4.0f * std::sin( in.m_time * 0.7f + static_cast<float>( i ) * 0.3f ) ) * in.m_dt;
            d.y += std::sin( in.m_time * 2.1f + static_cast<float>( i ) ) * 0.8f * in.m_dt;
        }
        else if ( in.m_env.m_drift > 0.02f )
        {
            d.x += ( 17.0f + 5.0f * std::sin( in.m_time * 0.9f + static_cast<float>( i ) * 0.3f ) ) * in.m_dt;
        }
        else if ( in.m_env.m_snow > in.m_env.m_rain )
        {
            d.y -= 1.6f * in.m_dt;
            d.x += std::sin( in.m_time * 1.3f + static_cast<float>( i ) ) * 0.5f * in.m_dt;
        }
        else
        {
            d.y -= 19.0f * in.m_dt;
        }
        Vector3 rel = Vector3Subtract( d, boxCenter );
        if ( rel.x > 30 )
            d.x -= 60;
        else if ( rel.x < -30 )
            d.x += 60;
        if ( rel.z > 30 )
            d.z -= 60;
        else if ( rel.z < -30 )
            d.z += 60;
        if ( d.y < -6 )
            d.y += 22;
        else if ( d.y > 16 )
            d.y -= 22;
        if ( in.m_env.m_dust > 0.02f && d.y > 7.0f ) d.y -= 13.0f;   // blowing sand stays low
    }
    const Vector3 shaftCenter = Vector3Scale( flatFwd, 30.0f );
    for ( Vector3 &d : m_shafts )
    {
        d = Vector3Subtract( d, delta );
        d.y = -3.0f;
        Vector3 rel = Vector3Subtract( d, shaftCenter );
        if ( rel.x > 45 )
            d.x -= 90;
        else if ( rel.x < -45 )
            d.x += 90;
        if ( rel.z > 70 )
            d.z -= 140;
        else if ( rel.z < -70 )
            d.z += 140;
    }
    const Vector3 streakCenter = Vector3Scale( flatFwd, 22.0f );
    for ( Vector3 &d : m_streaks )
    {
        d = Vector3Subtract( d, delta );
        Vector3 rel = Vector3Subtract( d, streakCenter );
        if ( rel.x > 14 )
            d.x -= 28;
        else if ( rel.x < -14 )
            d.x += 28;
        if ( rel.z > 40 )
            d.z -= 80;
        else if ( rel.z < -40 )
            d.z += 80;
    }

    const Vec3d origin = cam.m_pos;
    // The wind: one strength for all that it drives (the same weather as the swaying trees), counted in its own time
    // so a gust speeds the turning up without jumping it.
    m_windTime += ( seat == 0 ? std::min( 0.1f, GetFrameTime() ) : 0.0f ) *
                  ( 1.0f + 0.8f * in.m_env.m_rain + 0.4f * in.m_env.m_lightning + 0.3f * in.m_env.m_snow );
    drawShadows( in, cam, origin );
    m_gpu.mark( GpuTimer::SHADOWS );

    // Where the sun stands on screen, for the lens flare.
    m_flare = 0.0f;
    const Vector3 sun = sunDirection( in.m_env );
    if ( Vector3DotProduct( sun, Vector3Normalize( cam.m_forward ) ) > 0.2f && in.m_env.m_sunIntensity > 0.5f &&
         in.m_env.m_eclipse < 0.5f )
    {
        Camera3D c3{};
        c3.position = Vector3{ 0, 0, 0 };
        c3.target = cam.m_forward;
        c3.up = cam.m_up;
        c3.fovy = cam.m_fovY;
        c3.projection = CAMERA_PERSPECTIVE;
        const Vector2 p = GetWorldToScreenEx( Vector3Scale( sun, 500.0f ), c3, m_targetW, m_targetH );
        m_sunUv = Vector2{ p.x / static_cast<float>( m_targetW ), 1.0f - p.y / static_cast<float>( m_targetH ) };
        if ( m_sunUv.x > -0.1f && m_sunUv.x < 1.1f && m_sunUv.y > -0.1f && m_sunUv.y < 1.1f )
            m_flare = std::min( 1.0f, in.m_env.m_sunIntensity ) * ( 1.0f - in.m_env.m_cloudAmount * 0.6f );
    }

    BeginTextureMode( m_scene );
    ClearBackground( BLACK );
    drawSky( in, cam );
    drawWorld( in, cam, origin );
    EndTextureMode();
    m_gpu.mark( GpuTimer::SCENE );
    post( in );
    if ( seat == 1 ) swapView();
}

void Renderer::drawShadows( const SceneInput &in, const CameraView &cam, const Vec3d &origin )
{
    const Environment &e = in.m_env;
    const Vector3      sun = sunDirection( e );
    m_shadowStrength =
        in.m_shadows && sun.y > 0.07f && e.m_sunIntensity > 0.4f && e.m_eclipse < 0.5f
            ? clampf( ( e.m_sunIntensity - 0.4f ) * 1.5f, 0.0f, 0.85f ) * ( 1.0f - e.m_cloudAmount * 0.5f )
            : 0.0f;
    if ( m_shadowStrength <= 0.0f || !in.m_track || ( !in.m_world && !in.m_showcase ) ) return;
    auto pieceMatrix = [&]( const ScenePiece &p )
    {
        const Vector3 o = relativeTo( p.m_pos, origin );
        return MatrixMultiply( MatrixMultiply( MatrixScale( p.m_scale, p.m_scale, p.m_scale ),
                                                  MatrixMultiply( MatrixRotateX( -p.m_pitch ), MatrixRotateY( p.m_yaw ) ) ),
                               MatrixTranslate( o.x, o.y, o.z ) );
    };

    // The box follows the camera, snapped to the map's texels so the shadows do not shimmer.
    const Vector3 flatFwd = Vector3Normalize( Vector3{ cam.m_forward.x, 0.0f, cam.m_forward.z } );
    Vector3 center = in.m_showcase ? relativeTo( in.m_focus, origin ) : Vector3Scale( flatFwd, ShadowExtent * 0.3f );
    const Vector3 lightFwd = Vector3Negate( sun );
    const Vector3 lightRight = Vector3Normalize( Vector3CrossProduct( lightFwd, Vector3{ 0, 1, 0 } ) );
    const Vector3 lightUp = Vector3CrossProduct( lightRight, lightFwd );
    const RenderTexture2D &map = in.m_split ? m_shadowSmall : m_shadowMap;
    const double           texel = ShadowExtent / map.depth.width;
    const double  wx = origin.m_x + center.x, wy = origin.m_y + center.y, wz = origin.m_z + center.z;
    const double  cr = wx * lightRight.x + wy * lightRight.y + wz * lightRight.z;
    const double  cu = wx * lightUp.x + wy * lightUp.y + wz * lightUp.z;
    const float   dr = static_cast<float>( std::round( cr / texel ) * texel - cr );
    const float   du = static_cast<float>( std::round( cu / texel ) * texel - cu );
    center = Vector3Add( center, Vector3Add( Vector3Scale( lightRight, dr ), Vector3Scale( lightUp, du ) ) );

    Camera3D light{};
    light.position = Vector3Add( center, Vector3Scale( sun, 300.0f ) );
    light.target = center;
    light.up = Vector3{ 0, 1, 0 };
    light.fovy = ShadowExtent;
    light.projection = CAMERA_ORTHOGRAPHIC;
    rlSetClipPlanes( 1.0, 700.0 );
    BeginTextureMode( map );
    rlClearScreenBuffers();
    BeginMode3D( light );
    m_lightVP = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    rlDisableBackfaceCulling();
    const Track &track = *in.m_track;
    const double playerS = in.m_player ? in.m_player->m_s : 0.0;
    const LightVolume lit{ center, lightRight, lightUp, ShadowExtent * 0.5f };
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            const double c0 = static_cast<double>( c.m_index ) * ChunkLength;
            if ( c0 > playerS + ShadowExtent || c0 + ChunkLength < playerS - 60.0 ) continue;
            const Vector3 o = relativeTo( c.m_origin, origin );
            if ( !lit.sees( c.m_bounds.moved( o ) ) ) continue;
            if ( c.m_props.vertexCount ) DrawMesh( c.m_props, m_depthMaterial, MatrixTranslate( o.x, o.y, o.z ) );
            // Up close in full; what stands further ahead throws the shadow of its lighter model.
            const Mesh &scenery = c0 > playerS + 60.0 ? c.m_sceneryFar : c.m_scenery;
            if ( scenery.vertexCount ) DrawMesh( scenery, m_depthMaterial, MatrixTranslate( o.x, o.y, o.z ) );
            if ( c.m_life.vertexCount && c0 <= playerS + 60.0 && lifeVisible( c.m_index, in.m_lifePresence ) )
                DrawMesh( c.m_life, m_depthMaterial, MatrixTranslate( o.x, o.y, o.z ) );
            if ( c.m_lifeFair.vertexCount && c0 <= playerS + 60.0 && lifeVisible( c.m_index, in.m_lifeFair ) )
                DrawMesh( c.m_lifeFair, m_depthMaterial, MatrixTranslate( o.x, o.y, o.z ) );
        }
    drawMovers( in, cam, origin, m_depthMaterial, true );
    for ( const ScenePiece &p : in.m_pieces )
        if ( p.m_mesh && p.m_mesh->vertexCount && p.m_shadow )
            DrawMesh( *p.m_mesh, m_depthMaterial, pieceMatrix( p ) );
    if ( in.m_traffic )
        for ( const TrafficCar &t : in.m_traffic->m_cars )
            if ( std::abs( t.m_s - playerS ) < ShadowExtent )
            {
                Pose p = roadPose( track, t.m_s, t.m_x, t.m_yaw );
                p.m_pos.m_y += static_cast<double>( t.m_lift );
                const VehicleModel &vm = in.m_models->m_traffic[t.m_model];
                DrawMesh( t.m_down ? vm.m_bareFar : vehicleMesh( vm, true ), m_depthMaterial, leanMatrix( t, p, origin ) );
            }
    for ( const PoliceDraw &c : in.m_police )
        if ( std::abs( c.m_s - playerS ) < ShadowExtent )
            DrawMesh( vehicleMesh( in.m_models->m_traffic[static_cast<size_t>( c.m_model )], true ), m_depthMaterial,
                      poseMatrix( roadPose( track, c.m_s, c.m_x, c.m_yaw ), origin ) );
    for ( const CarDraw &c : in.m_cars )
        if ( c.m_alpha >= 1.0f && std::abs( c.m_s - playerS ) < ShadowExtent )
        {
            const Matrix at = poseMatrix( roadPose( track, c.m_s, c.m_x, c.m_yaw ), origin );
            DrawMesh( c.m_mesh ? *c.m_mesh : in.m_models->playerCar( c.m_car, c.m_paint, true ), m_depthMaterial,
                      c.m_lean == 0.0f ? at : MatrixMultiply( MatrixRotateZ( c.m_lean ), at ) );
        }
    if ( in.m_player && in.m_models->m_bike.m_on )
        drawBike( in.m_models->m_bike, *in.m_player, poseMatrix( in.m_player->pose( track ), origin ), false,
                  in.m_pillion, in.m_greeting, m_depthMaterial );
    else if ( in.m_player )
        DrawMesh( in.m_models->m_liveryFar.vaoId ? in.m_models->m_liveryFar
                                                 : in.m_models->playerCar( in.m_car, in.m_paint, true ),
                  m_depthMaterial, poseMatrix( in.m_player->pose( track ), origin ) );
    if ( in.m_other && std::abs( in.m_other->m_s - playerS ) < ShadowExtent )
    {
        const Matrix at = poseMatrix( in.m_other->pose( track ), origin );
        if ( in.m_otherDress && in.m_otherDress->m_bike.m_on )
            drawBike( in.m_otherDress->m_bike, *in.m_other, at, false, false, false, m_depthMaterial );
        else
            DrawMesh( in.m_otherDress && in.m_otherDress->m_liveryFar.vaoId
                          ? in.m_otherDress->m_liveryFar
                          : in.m_models->playerCar( in.m_otherCar, in.m_otherPaint, true ),
                      m_depthMaterial, at );
    }
    rlEnableBackfaceCulling();
    EndMode3D();
    EndTextureMode();
}

const Mesh *Renderer::figureMesh( const Look &look, double dist, uint8_t ride )
{
    // The finest mesh only right beside the car, where its faces and fingers show; then the round baked one, which
    // costs a third of the memory.
    const double        seen = std::abs( dist ) * m_figureScale;
    const FigureDetailE detail = seen > PedestrianFar ? FigureDetailE::FAR
                                 : seen > FigureNear  ? FigureDetailE::MIDDLE
                                 : seen > FigureClose ? FigureDetailE::BAKED
                                                      : FigureDetailE::NEAR;
    auto ready = [&]( FigureDetailE how, int as ) -> const Mesh *
    {
        const auto found = m_figures.find( hash64( look.m_key + static_cast<uint64_t>( how ) * 0x1000000ull +
                                                   static_cast<uint64_t>( as ) * 0x10000ull ) );
        if ( found == m_figures.end() ) return nullptr;
        found->second.m_used = m_figureFrame;
        return &found->second.m_mesh;
    };
    if ( const Mesh *mesh = ready( detail, ride ) ) return mesh;
    if ( m_figureMs >= FigureBudgetMs )
    {   // No time left this frame: as they were a moment ago, more or less fine, or in the pose before.
        for ( FigureDetailE how : { FigureDetailE::BAKED, FigureDetailE::MIDDLE, FigureDetailE::FAR, FigureDetailE::NEAR } )
            if ( const Mesh *mesh = ready( how, ride ) ) return mesh;
        if ( ride >= FigureThrown )
            for ( int as = FigureThrown + ( ride - FigureThrown ) % 2; as < FigureThrown + 2 * FigurePoses; as += 2 )
                if ( const Mesh *mesh = ready( detail, as ) ) return mesh;
        return nullptr;
    }
    const uint64_t key = hash64( look.m_key + static_cast<uint64_t>( detail ) * 0x1000000ull +
                                 static_cast<uint64_t>( ride ) * 0x10000ull );
    const double   began = GetTime();
    if ( m_figures.size() > 48 )
        std::erase_if( m_figures,
                       [&]( auto &entry )
                       {   // those not drawn for a while; the ones in view stay
                           if ( m_figureFrame - entry.second.m_used < 60 ) return false;
                           UnloadMesh( entry.second.m_mesh );
                           return true;
                       } );
    MeshBuilder mb;
    if ( ride >= FigureThrown )
    {
        // A rider off a two-wheeler: the pose and whether with a helmet are in the number (its colour in the look's).
        const int code = ride - FigureThrown;
        buildThrownRider( mb, look, static_cast<RiderPoseE>( code / 2 ), code % 2 != 0, look.m_headColor, detail );
    }
    else if ( ride )
        buildRider( mb, look, ride, detail );
    else
        buildFigure( look, mb, detail );
    const Mesh *made = &m_figures.emplace( key, Figure{ mb.upload(), m_figureFrame } ).first->second.m_mesh;
    m_figureMs += ( GetTime() - began ) * 1000.0;
    return made;
}

const Mesh &Renderer::ballMesh( const PlayBallSpec &spec )
{
    const uint64_t key = hash64( static_cast<uint64_t>( spec.m_color.r ) << 24 | static_cast<uint64_t>( spec.m_color.g ) << 16 |
                                 static_cast<uint64_t>( spec.m_color.b ) << 8 | ( spec.m_flat ? 1u : 0u ) |
                                 static_cast<uint64_t>( spec.m_radius * 1000.0f ) << 32 );
    const auto     found = m_ballMeshes.find( key );
    if ( found != m_ballMeshes.end() ) return found->second;
    MeshBuilder mb;
    mb.blob( Vector3{ 0.0f, 0.0f, 0.0f }, Vector3{ spec.m_radius, spec.m_radius * ( spec.m_flat ? 0.5f : 1.0f ), spec.m_radius },
             spec.m_color, 1, 0.0f );
    return m_ballMeshes.emplace( key, mb.upload() ).first->second;
}

const Mesh &Renderer::dogMesh( int coat, int part )
{
    const uint64_t key = static_cast<uint64_t>( coat & 3 ) * 4 + static_cast<uint64_t>( part );
    const auto     found = m_dogMeshes.find( key );
    if ( found != m_dogMeshes.end() ) return found->second;
    return m_dogMeshes.emplace( key, dogPart( lifeDogCoat( coat ), part ).upload() ).first->second;
}

const Renderer::RoamMesh &Renderer::roamMesh( const std::string &species, int part )
{
    const auto key = std::make_pair( species, part );
    if ( const auto found = m_roamMeshes.find( key ); found != m_roamMeshes.end() ) return found->second;
    AnimalSpec spec;
    spec.m_kind = species;
    spec.m_pose = part == 3 ? AnimalPoseE::GRAZE : AnimalPoseE::STAND;
    MeshBuilder mb;
    RoamMesh    out;
    if ( part == 1 || part == 2 )
    {
        out.m_legZ = animalLegZ( species, part == 1 );
        mb = animalHalf( spec, part == 1, out.m_legZ );
    }
    else
    {
        buildAnimal( mb, spec, AnimalDetailE::NEAR );
        const Vector3 e = mb.extent();
        out.m_width = std::max( 0.2f, e.x );
        out.m_length = std::max( 0.4f, e.z * 1.4f );
    }
    out.m_mesh = mb.upload();
    return m_roamMeshes.emplace( key, out ).first->second;
}

const Mesh &Renderer::machineMesh( const WorkJob &job, int paint, bool far )
{
    const WorkLine &line = job.m_line;
    const Color     col = line.m_colours[static_cast<size_t>( paint ) % line.m_colours.size()];
    // People are dressed as the country is; a tractor's driver alone does not tell countries apart.
    const uint64_t land = job.m_country && line.m_machine >= MachineE::OLIVE
                              ? static_cast<uint64_t>( countryIndex( job.m_country ) + 1 )
                              : 0u;
    const uint64_t key = ( land << 48 ) | ( static_cast<uint64_t>( line.m_machine ) << 40 ) |
                         ( static_cast<uint64_t>( line.m_implement ) << 34 ) | ( static_cast<uint64_t>( job.m_form ) << 26 ) |
                         ( static_cast<uint64_t>( col.r ) << 17 ) | ( static_cast<uint64_t>( col.g ) << 9 ) |
                         ( static_cast<uint64_t>( col.b ) << 1 ) | ( far ? 1u : 0u );
    const auto found = m_workMeshes.find( key );
    if ( found != m_workMeshes.end() ) return found->second;
    MeshBuilder mb;
    buildMachine( mb, line.m_machine, line.m_implement, col, far, job.m_form, job.m_country, far );
    mb.tagWheels();
    return m_workMeshes.emplace( key, mb.upload() ).first->second;
}

const Mesh &Renderer::reelMesh( MachineE machine )
{
    const uint64_t key = 0x4000000000000000ull + static_cast<uint64_t>( machine );
    const auto     found = m_workMeshes.find( key );
    if ( found != m_workMeshes.end() ) return found->second;
    MeshBuilder    mb;
    const WorkReel reel = workReel( machine );
    buildReel( mb, reel.m_radius, reel.m_half, false );
    return m_workMeshes.emplace( key, mb.upload() ).first->second;
}

const Mesh &Renderer::workExtraMesh( float width )
{
    const uint64_t key = 0x8000000000000000ull + static_cast<uint64_t>( width * 100.0f );
    const auto     found = m_workMeshes.find( key );
    if ( found != m_workMeshes.end() ) return found->second;
    MeshBuilder mb;
    if ( width > 0.0f )
        buildTurnedEarth( mb, width );
    else
    {
        AnimalSpec gull;
        gull.m_kind = "gull";
        gull.m_pose = AnimalPoseE::FLY;
        gull.m_herd = true;
        gull.m_budget = 90;
        buildAnimal( mb, gull, AnimalDetailE::NEAR );
    }
    return m_workMeshes.emplace( key, mb.upload() ).first->second;
}

void Renderer::drawMovers( const SceneInput &in, const CameraView &cam, const Vec3d &origin, const Material &mat,
                            bool shadows )
{
    if ( !in.m_models ) return;
    const Models &models = *in.m_models;
    constexpr int   MaxMovers = 64;        // drawn a frame, the nearest first
    constexpr float MoverRange = 420.0f;   // m: a near chunk reaches 400 m ahead, and its far mesh is not drawn
    struct Item
    {
        const Mover *m_mover;   // the mover
        Vector3      m_at;      // where its prop stands, from the camera
        float        m_d2;      // squared distance
    };
    std::vector<Item> items;
    const double      playerS = in.m_player ? in.m_player->m_s : ( shadows ? 0.0 : cam.m_pos.m_z );
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            if ( c.m_movers.empty() ) continue;
            const double c0 = static_cast<double>( c.m_index ) * ChunkLength;
            if ( shadows )
            {   // as drawShadows() picks the meshes: the near one up to 60 m ahead
                if ( c0 > playerS + 60.0 || c0 + ChunkLength < playerS - 60.0 ) continue;
            }
            else if ( !upClose( c, playerS - m_lodCut ) ||
                      ( in.m_player && c0 + ChunkLength < in.m_player->m_s - in.m_behind ) )
                continue;
            const Vector3 o = relativeTo( c.m_origin, origin );
            for ( const Mover &m : c.m_movers )
            {
                const Vector3 at = Vector3Add( o, m.m_pos );
                const float   d2 = Vector3DotProduct( at, at );
                if ( d2 > ( shadows ? 200.0f * 200.0f : MoverRange * MoverRange ) ) continue;
                // Well behind the camera: not seen.
                if ( !shadows && Vector3DotProduct( at, cam.m_forward ) < -40.0f * m.m_scale ) continue;
                items.push_back( { &m, at, d2 } );
            }
        }
    for ( const Mover &m : in.m_movers )
        items.push_back( { &m, relativeTo( Vec3d{ m.m_pos.x, m.m_pos.y, m.m_pos.z }, origin ), 0.0f } );
    const size_t n = std::min<size_t>( items.size(), MaxMovers );
    std::partial_sort( items.begin(), items.begin() + static_cast<long>( n ), items.end(),
                       []( const Item &a, const Item &b ) { return a.m_d2 < b.m_d2; } );
    // Parts that share a mesh go to the card in one draw (a wind farm's blades, the wheels of a row of carts). The
    // painted meshes are dropped here, before any is remembered for this frame.
    if ( m_keyedParts.size() > 200 )
    {
        for ( auto &[k, mesh] : m_keyedParts ) UnloadMesh( mesh );
        m_keyedParts.clear();
    }
    std::vector<std::pair<const Mesh *, std::vector<Matrix>>> groups;
    for ( size_t i = 0; i < n; ++i )
    {
        const Mover     &m = *items[i].m_mover;
        const PartModel *part = models.part( m.m_kind, m.m_variant, m.m_part );
        if ( !part || !part->m_gpu.vertexCount ) continue;
        const Mesh *gpu = &part->m_gpu;
        if ( part->m_keyed && m.m_keyed && !shadows )
        {   // Painted for its place: one mesh per paint, made when first seen.
            uint64_t key = hash64( static_cast<uint64_t>( m.m_kind ) * 7919 + m.m_variant * 131 + m.m_part );
            for ( const Color &k : m.m_keys )
                key = hash64( key * 31 + static_cast<uint64_t>( k.r ) * 65536 + static_cast<uint64_t>( k.g ) * 256 + k.b );
            auto found = m_keyedParts.find( key );
            if ( found == m_keyedParts.end() )
            {
                MeshBuilder painted;
                painted.append( part->m_mesh, Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1.0f, m.m_keys );
                found = m_keyedParts.emplace( key, painted.upload() ).first;
            }
            gpu = &found->second;
        }
        const float angle = partAngle( *part, part->m_wind ? m_windTime : in.m_time, m.m_phase );
        Matrix      mat4 = MatrixMultiply( partMatrix( *part, angle ), MatrixScale( m.m_scale, m.m_scale, m.m_scale ) );
        const Vector3 F = headingForward( m.m_yaw );
        mat4 = MatrixMultiply( mat4, MatrixRotateY( std::atan2( F.x, F.z ) ) );
        const Vector3 at = items[i].m_at;
        mat4 = MatrixMultiply( mat4, MatrixTranslate( at.x, at.y, at.z ) );
        if ( shadows )
        {   // The shadow pass's shader takes no instances.
            DrawMesh( *gpu, mat, mat4 );
            continue;
        }
        auto group = std::find_if( groups.begin(), groups.end(), [gpu]( const auto &g ) { return g.first == gpu; } );
        if ( group == groups.end() ) group = groups.insert( groups.end(), { gpu, {} } );
        group->second.push_back( mat4 );
    }
    for ( const auto &[mesh, matrices] : groups ) drawMany( *mesh, matrices );
}

void Renderer::drawSky( const SceneInput &in, const CameraView &cam )
{
    const Environment &e = in.m_env;
    const Shader      &s = m_sky.m_shader;
    const Vector3      fwd = Vector3Normalize( cam.m_forward );
    const Vector3      right = Vector3Normalize( Vector3CrossProduct( fwd, cam.m_up ) );
    const Vector3      up = Vector3CrossProduct( right, fwd );
    BeginShaderMode( s );
    setV2( s, "resolution", static_cast<float>( m_targetW ), static_cast<float>( m_targetH ) );
    setV3( s, "camRight", right );
    setV3( s, "camUp", up );
    setV3( s, "camForward", fwd );
    setF( s, "tanHalfFov", std::tan( cam.m_fovY * 0.5f * DEG2RAD ) );
    setF( s, "aspect", static_cast<float>( m_targetW ) / static_cast<float>( m_targetH ) );
    setV3( s, "zenith", linearRgb( e.m_skyZenith ) );
    setV3( s, "horizon", linearRgb( e.m_skyHorizon ) );
    setV3( s, "fogColor", linearRgb( e.m_fogColor ) );
    setV3( s, "sunDir", sunDirection( e ) );
    setV3( s, "sunColor", Vector3Scale( linearRgb( e.m_sunColor ), std::min( 1.0f, e.m_sunIntensity ) ) );
    setF( s, "sunRadius", e.m_sunSize * DEG2RAD );
    setF( s, "sunStripes", e.m_sunStripes );
    setV3( s, "mountNear", linearRgb( e.m_mountainNear ) );
    setV3( s, "mountFar", linearRgb( e.m_mountainFar ) );
    setF( s, "mountHeight", e.m_mountainHeight );
    setF( s, "mountSeed", in.m_track ? static_cast<float>( in.m_track->seed() % 97 ) * 0.37f : 1.0f );
    peakUniforms( s, e );
    setF( s, "clouds", e.m_cloudAmount );
    setV3( s, "cloudColor", linearRgb( e.m_cloudColor ) );
    setF( s, "stars", e.m_stars );
    setF( s, "time", in.m_time );
    setF( s, "flash", in.m_flash );
    airSkyUniforms( s, e );
    const float d = static_cast<float>( ViewDistance );
    setF( s, "horizonDrop", std::atan( ( Bend * d * d + 3.0f ) / d ) );
    setF( s, "aurora", e.m_aurora );
    setF( s, "halo", e.m_halo );
    setF( s, "rainbow", e.m_rainbow );
    setF( s, "eclipse", e.m_eclipse );
    const float pe = e.m_planetElevation * DEG2RAD, pa = e.m_planetAzimuth * DEG2RAD;
    setV3( s, "planetDir",
           Vector3{ -std::sin( pa ) * std::cos( pe ), std::sin( pe ), std::cos( pa ) * std::cos( pe ) } );
    setF( s, "planetRadius", e.m_planetSize * DEG2RAD );
    setV3( s, "planetColor", linearRgb( e.m_planetColor ) );
    DrawRectangle( 0, 0, m_targetW, m_targetH, WHITE );
    EndShaderMode();
}

void Renderer::drawWorld( const SceneInput &in, const CameraView &cam, const Vec3d &origin )
{
    const Environment &e = in.m_env;
    const Models      &models = *in.m_models;
    const Track       &track = *in.m_track;
    const Shader      &s = m_world.m_shader;
    m_figureMs = 0.0;
    ++m_figureFrame;
    m_plateCache.frame();

    Camera3D c3{};
    c3.position = Vector3{ 0, 0, 0 };
    c3.target = cam.m_forward;
    c3.up = cam.m_up;
    c3.fovy = cam.m_fovY;
    c3.projection = CAMERA_PERSPECTIVE;
    rlSetClipPlanes( NearPlane, FarPlane );
    BeginMode3D( c3 );
    rlDisableBackfaceCulling();

    // The same for both of the world's shaders.
    Pose playerPose{};
    auto uniforms = [&]( const Shader &s )
    {
        setV3( s, "camPos", Vector3{ 0, 0, 0 } );
        setF( s, "bend", Bend );
        setV3( s, "sunDir", sunDirection( e ) );
        setV3( s, "sunColor", Vector3Scale( linearRgb( e.m_sunColor ), e.m_sunIntensity ) );
        setV3( s, "ambTop", linearRgb( e.m_ambientTop ) );
        setV3( s, "ambBottom", linearRgb( e.m_ambientBottom ) );
        setV3( s, "fogColor", linearRgb( e.m_fogColor ) );
        setF( s, "fogDensity", e.m_fogDensity );
        setF( s, "viewDist", static_cast<float>( ViewDistance ) - 40.0f );
        setV3( s, "skyColor", Vector3Lerp( linearRgb( e.m_skyHorizon ), linearRgb( e.m_skyZenith ), 0.3f ) );
        setF( s, "wetness", std::max( e.m_rain, e.m_snow * 0.4f ) );
        setF( s, "slush", in.m_slush );
        setF( s, "groundFog", e.m_groundFog );
        setF( s, "writeMirror", 0.0f );
        setF( s, "flash", in.m_flash * 0.8f );
        setF( s, "gridGlow", in.m_surface.m_gridGlow );
        setF( s, "time", std::fmod( in.m_time, 1000.0f ) );
        setF( s, "wind", 1.0f + in.m_env.m_rain * 1.5f + in.m_env.m_lightning * 0.8f + in.m_env.m_snow * 0.5f );
        setV2( s, "swayOffset", static_cast<float>( std::fmod( origin.m_x, 450.0 ) ),
               static_cast<float>( std::fmod( origin.m_z, 450.0 ) ) );
        setF( s, "objectShade", 1.0f );
        setF( s, "objectAlpha", 1.0f );
        airSceneUniforms( s, e );
        // The clouds' shadows drift with the wind; their pattern is placed by where the camera is (it repeats every 4096 m,
        // as its noise does).
        setF( s, "windowGlow", in.m_windowGlow );
        setF( s, "wheelRoll", 0.0f );
        setF( s, "pedStride", 0.0f );
        setF( s, "grime", 0.0f );
        setF( s, "cloudShadow", in.m_cloudShadow );
        setV2( s, "cloudOffset", static_cast<float>( std::fmod( origin.m_x + static_cast<double>( in.m_time ) * 7.0, 4096.0 ) ),
               static_cast<float>( std::fmod( origin.m_z + static_cast<double>( in.m_time ) * 3.0, 4096.0 ) ) );
        setF( s, "shadowStrength", m_shadowStrength );
        const RenderTexture2D &shadowMap = in.m_split ? m_shadowSmall : m_shadowMap;
        setF( s, "shadowTexel", 1.0f / static_cast<float>( shadowMap.depth.width ) );
        SetShaderValueMatrix( s, uniformAt( s, "lightVP" ), m_lightVP );
        {
            const int slot = ShadowSlot;
            rlActiveTextureSlot( ShadowSlot );
            rlEnableTexture( shadowMap.depth.id );
            rlActiveTextureSlot( 0 );
            SetShaderValue( s, uniformAt( s, "shadowMap" ), &slot, SHADER_UNIFORM_INT );
        }
        setV3( s, "gridColor", Vector3{ 0.02f, 0.75f, 1.0f } );
        setV2( s, "gridOffset", static_cast<float>( std::fmod( origin.m_x, 12.0 ) ),
               static_cast<float>( std::fmod( origin.m_z, 12.0 ) ) );
        if ( in.m_player )
        {
            playerPose = in.m_player->pose( track );
            const Vector3 pos = relativeTo( playerPose.m_pos, origin );
            setV3( s, "headPos",
                   Vector3Add( Vector3Add( pos, Vector3Scale( playerPose.m_forward, 2.3f ) ),
                               Vector3Scale( playerPose.m_up, 0.7f ) ) );
            setV3( s, "headDir",
                   Vector3Normalize( Vector3Subtract( playerPose.m_forward, Vector3Scale( playerPose.m_up, 0.07f ) ) ) );
            setF( s, "headStrength",
                  std::max( { e.m_headlights, inTunnel( track, in.m_player->m_s ), 1.6f * in.m_headFlash } ) );
        }
        else
        {
            setF( s, "headStrength", 0.0f );
        }
    };
    uniforms( m_ground.m_shader );
    uniforms( s );

    // The chunks (those kept behind the car for looking back only when looking back). The ground first, unblended: its
    // alpha says how much it mirrors (the wet road, the puddles), for the mirror pass.
    auto shown = [&]( const Chunk &c )
    { return !in.m_player || static_cast<double>( c.m_index + 1 ) * ChunkLength >= in.m_player->m_s - in.m_behind; };
    // Of those, only what can be on screen.
    const ViewVolume view = ViewVolume::of( cam.m_forward, cam.m_up, cam.m_fovY,
                                            static_cast<float>( m_targetW ) / static_cast<float>( m_targetH ), NearPlane,
                                            FarPlane, Bend );
    auto seen = [&]( const Chunk &c )
    { return view.sees( c.m_bounds.moved( relativeTo( c.m_origin, origin ) ) ); };
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    setF( s, "writeMirror", 1.0f );
    setF( m_ground.m_shader, "writeMirror", 1.0f );
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            const Vector3 o = relativeTo( c.m_origin, origin );
            if ( shown( c ) && c.m_ground.vertexCount && seen( c ) )
                DrawMesh( c.m_ground, m_groundMaterial, MatrixTranslate( o.x, o.y, o.z ) );
        }
    if ( in.m_models && in.m_models->m_puddle.vertexCount )
    {
        std::vector<Matrix> puddles;
        for ( const ScenePiece &p : in.m_puddles )
        {
            const Vector3 o = relativeTo( p.m_pos, origin );
            puddles.push_back( MatrixMultiply( MatrixRotateY( p.m_yaw ), MatrixTranslate( o.x, o.y, o.z ) ) );
        }
        drawMany( in.m_models->m_puddle, puddles );
    }
    setF( s, "writeMirror", 0.0f );
    rlEnableColorBlend();
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            const Vector3 o = relativeTo( c.m_origin, origin );
            if ( !shown( c ) || !seen( c ) ) continue;
            if ( c.m_props.vertexCount ) DrawMesh( c.m_props, m_material, MatrixTranslate( o.x, o.y, o.z ) );
            // The scenery from afar beyond LodDistance.
            const Mesh &scenery =
                upClose( c, ( in.m_player ? in.m_player->m_s : cam.m_pos.m_z ) - m_lodCut ) ? c.m_scenery : c.m_sceneryFar;
            if ( scenery.vertexCount ) DrawMesh( scenery, m_material, MatrixTranslate( o.x, o.y, o.z ) );
            // The people of the street and village scenes, up close, when the street is busy.
            if ( c.m_life.vertexCount && upClose( c, ( in.m_player ? in.m_player->m_s : cam.m_pos.m_z ) - m_lodCut ) &&
                 lifeVisible( c.m_index, in.m_lifePresence ) )
                DrawMesh( c.m_life, m_material, MatrixTranslate( o.x, o.y, o.z ) );
            if ( c.m_lifeFair.vertexCount && upClose( c, ( in.m_player ? in.m_player->m_s : cam.m_pos.m_z ) - m_lodCut ) &&
                 lifeVisible( c.m_index, in.m_lifeFair ) )
                DrawMesh( c.m_lifeFair, m_material, MatrixTranslate( o.x, o.y, o.z ) );
        }
    // The moving parts of what stands near the road.
    drawMovers( in, cam, origin, m_material, false );
    // The soft patches on the ground under what stands on it, up close: they only darken, and leave the alpha the
    // mirror pass reads as it is.
    if ( in.m_world )
    {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlSetBlendFactorsSeparate( RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO, RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD );
        BeginBlendMode( BLEND_CUSTOM_SEPARATE );
        for ( const Chunk &c : in.m_world->chunks() )
        {
            if ( !shown( c ) || !c.m_decals.vertexCount || !seen( c ) ||
                 !upClose( c, ( in.m_player ? in.m_player->m_s : cam.m_pos.m_z ) - m_lodCut ) )
                continue;
            const Vector3 o = relativeTo( c.m_origin, origin );
            DrawMesh( c.m_decals, m_material, MatrixTranslate( o.x, o.y, o.z ) );
        }
        EndBlendMode();
        rlEnableDepthMask();
    }
    // Lone models (the landmark viewer, a crossing).
    for ( const ScenePiece &p : in.m_pieces )
    {
        if ( !p.m_mesh || !p.m_mesh->vertexCount ) continue;
        const Vector3 o = relativeTo( p.m_pos, origin );
        DrawMesh( *p.m_mesh, m_material,
                  MatrixMultiply( MatrixMultiply( MatrixScale( p.m_scale, p.m_scale, p.m_scale ),
                                                  MatrixMultiply( MatrixRotateX( -p.m_pitch ), MatrixRotateY( p.m_yaw ) ) ),
                                  MatrixTranslate( o.x, o.y, o.z ) ) );
    }

    // Vehicles and cones.
    const double playerS = in.m_player ? in.m_player->m_s : cam.m_pos.m_z;
    struct Shadow
    {
        Pose  m_pose;
        float m_w, m_l;
    };
    std::vector<Shadow> shadows;
    // What comes between the eye and the own car (solidBeforeEye()): drawn see-through after everything solid.
    struct Veiled
    {
        const Mesh *m_mesh;
        Matrix      m_at;
        float       m_alpha;
    };
    std::vector<Veiled> veiled;
    float               otherBike = 1.0f;   // the second player's motorcycle: how solid it is drawn
    const bool          follows = in.m_player && in.m_drawPlayer;
    const Pose          own = in.m_player ? in.m_player->pose( track ) : Pose{};
    const auto          solid = [&]( const Pose &p, double carS, float width, float length, float height )
    {
        return follows && std::abs( carS - playerS ) < 24.0
                   ? solidBeforeEye( p, width, length, height, cam.m_pos, own, in.m_player->m_spec.m_width )
                   : 1.0f;
    };
    if ( in.m_traffic )
    {
        setV3( s, "grimeColor", linearRgb( in.m_carDirt.m_color ) );
        for ( const TrafficCar &c : in.m_traffic->m_cars )
        {
            if ( c.m_s - playerS > ViewDistance ) continue;
            const float wobble = c.m_hitTimer > 0.0f ? std::sin( c.m_hitTimer * 25.0f ) * 0.08f * c.m_hitTimer : 0.0f;
            Pose        p = roadPose( track, c.m_s, c.m_x, c.m_yaw + wobble );
            p.m_pos.m_y += static_cast<double>( c.m_lift );
            setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, c.m_s ) );
            // Its wheels turn as it rolls (the shader turns what MeshBuilder::tagWheels marked); what comes the other
            // way rolls forward as its distance falls.
            const double rolled = std::fmod( c.m_s, 4096.0 );
            setF( s, "wheelRoll", static_cast<float>( c.m_oncoming ? 4096.0 - rolled : rolled ) + 0.001f );
            const VehicleModel &model = models.m_traffic[c.m_model];
            if ( const float k = c.m_animal || c.m_swim || c.m_down
                                     ? 1.0f
                                     : solid( p, c.m_s, c.m_width, c.m_length, c.m_length > 6.0f ? 3.2f : 1.5f );
                 k < 1.0f )
            {
                veiled.push_back( { &vehicleMesh( model, false ), leanMatrix( c, p, origin ), k } );
                if ( c.m_lift < 0.5f ) shadows.push_back( { p, c.m_width, c.m_length } );
                setF( s, "wheelRoll", 0.0f );
                continue;
            }
            // The dirt of the land it drives in: lorries and buses more, patrol cars little, two-wheelers and animals none.
            if ( !c.m_animal && !c.m_swim && !model.m_twoWheeler )
            {
                const float kind = model.m_police ? 0.3f : model.m_truck || c.m_length > 6.0f ? 1.3f : 1.0f;
                setF( s, "grime", upkeepCarGrime( in.m_carDirt, c.m_plate, kind, in.m_env.m_rain ) );
                setF( s, "grimeBase", static_cast<float>( relativeTo( p.m_pos, origin ).y ) );
            }
            DrawMesh( c.m_down ? ( std::abs( c.m_s - playerS ) > CarFar ? model.m_bareFar : model.m_bare )
                               : vehicleMesh( model, std::abs( c.m_s - playerS ) > CarFar ),
                      m_material,
                      leanMatrix( c, p, origin ) );
            setF( s, "wheelRoll", 0.0f );
            setF( s, "grime", 0.0f );
            if ( c.m_siren )
            {
                // On a run: the light bar flashes, and the lamps on the back answer it.
                const VehicleModel &vm = models.m_traffic[c.m_model];
                const int           phase = static_cast<int>( in.m_time * 5.0f ) & 1;
                const Matrix        m = poseMatrix( p, origin );
                DrawMesh( models.m_policeFlash[static_cast<size_t>( flashMesh( vm.m_lamps, phase ) )], m_material,
                          MatrixMultiply( MatrixTranslate( vm.m_light.x, vm.m_light.y, vm.m_light.z ), m ) );
                DrawMesh(
                    models.m_policeFlash[static_cast<size_t>( flashMesh( vm.m_lamps, 1 - phase ) )], m_material,
                    MatrixMultiply( MatrixTranslate( 0.0f, vm.m_light.y - 0.12f, -vm.m_length * 0.5f + 0.15f ), m ) );
            }
            const double ahead = c.m_s - playerS;
            if ( !c.m_animal && !c.m_down && !c.m_swim && ahead > -10.0 && ahead < 90.0 )
            {
                // Its number plates: behind, and on what comes the other way the one at its front until it has gone by.
                const bool       two = model.m_twoWheeler;
                const PlateKindE kind = two               ? PlateKindE::TWO_WHEELER
                                        : model.m_truck && model.m_plateKind == PlateKindE::CAR ? PlateKindE::TRUCK
                                                                                                : model.m_plateKind;
                const bool       front = c.m_oncoming && ahead > 0.0 && !two;
                // (A swarm's scooters share a number: where each rides in its lane tells them apart.)
                const uint64_t number = c.m_plate + static_cast<uint64_t>( std::lround( c.m_xOff * 1000.0f ) ) * 4099u;
                const Mesh    *mesh = m_plateCache.mesh( number, c.m_plateAt, kind, !front, std::abs( ahead ) < PlateNear,
                                                         m_plateYear );
                if ( mesh )
                {
                    float up = front ? 0.42f : 0.5f, back = c.m_length * 0.5f + 0.02f;
                    if ( two && model.m_tailLamp.z < 0.0f )
                    {   // Under its one tail lamp.
                        up = model.m_tailLamp.y - 0.17f;
                        back = -model.m_tailLamp.z + 0.015f;
                    }
                    const Matrix local = front ? MatrixMultiply( MatrixRotateY( PI ), MatrixTranslate( 0.0f, up, back ) )
                                               : MatrixTranslate( 0.0f, up, -back );
                    DrawMesh( *mesh, m_material, MatrixMultiply( local, leanMatrix( c, p, origin ) ) );
                }
            }
            if ( c.m_lift < 0.5f && !c.m_swim ) shadows.push_back( { p, c.m_width, c.m_length } );
        }
        // Road works, one draw per shape (never in a tunnel); the dummy flagmen wave.
        std::map<const Mesh *, std::vector<Matrix>> works;
        for ( const Obstacle &o : in.m_traffic->m_obstacles )
        {
            Matrix m;
            if ( o.m_knocked )
            {
                const Vector3 rel = relativeTo( o.m_pos, origin );
                m = MatrixMultiply( MatrixRotate( o.m_axis, o.m_angle ), MatrixTranslate( rel.x, rel.y, rel.z ) );
            }
            else
                m = poseMatrix( roadPose( track, o.m_s, o.m_x, 0.0f ), origin );
            if ( !o.m_kind )
            {
                works[&models.m_worksLine[o.m_style][o.m_variant]].push_back( m );
                continue;
            }
            const int dir = o.m_kind == 2 ? 1 : 0;
            works[&models.m_worksSign[o.m_style][dir]].push_back( m );
            if ( o.m_style == static_cast<uint8_t>( WorksSignE::DUMMY ) )
            {
                const float side = dir ? -1.0f : 1.0f;
                const float swing = side * ( 1.9f + 0.55f * std::sin( in.m_time * 4.0f ) );
                works[&models.m_worksArm].push_back( MatrixMultiply(
                    MatrixMultiply( MatrixRotateZ( swing ), MatrixTranslate( side * 0.3f, 1.45f, 0.0f ) ), m ) );
            }
        }
        for ( const Worksite &w : in.m_traffic->m_sites )
        {
            const Pose p = roadPose( track, w.m_s, w.m_x, 0.0f );
            works[&models.m_worksMachine[static_cast<size_t>( w.m_machine )]].push_back( poseMatrix( p, origin ) );
            shadows.push_back( { p, 2.0f * WorksMachineHalfW, 2.0f * WorksMachineHalfL } );
        }
        for ( const WorkPerson &w : in.m_traffic->m_workers )
        {
            const double dist = w.m_s - playerS;
            if ( dist > ViewDistance || dist < -static_cast<double>( in.m_behind ) ) continue;
            const Pose p = roadPose( track, w.m_s, w.m_x, w.m_yaw );
            shadows.push_back( { p, 0.55f, 0.5f } );
            if ( w.m_flag )
            {
                // The flag in their hand, waved up and down.
                const Pose  hand = roadPose( track, w.m_s, w.m_x, 0.0f );
                const float open = w.m_x > 0.0f ? 1.0f : -1.0f;   // the road's side, in the meshes' x
                Matrix      cloth = MatrixRotateZ( -open * ( 0.65f + 0.35f * std::sin( in.m_time * 3.5f ) ) );
                if ( open < 0.0f ) cloth = MatrixMultiply( MatrixRotateY( PI ), cloth );
                works[&models.m_worksFlag].push_back( MatrixMultiply(
                    MatrixMultiply( cloth, MatrixTranslate( open * 0.36f, 1.05f, 0.0f ) ), poseMatrix( hand, origin ) ) );
            }
            if ( const Mesh *figure = figureMesh( w.m_look, dist, 0 ) )
                DrawMesh( *figure, m_material, poseMatrix( p, origin ) );
        }
        setF( s, "objectShade", 1.0f );
        // The riders off their two-wheelers (whatever the setting PEDESTRIANS says: they are traffic).
        for ( const Rider &r : in.m_traffic->m_riders )
        {
            const double dist = r.m_s - playerS;
            if ( dist > ViewDistance || dist < -static_cast<double>( in.m_behind ) ) continue;
            RiderPoseE pose = RiderPoseE::STAND;
            if ( r.m_state == RiderStateE::FLIES || r.m_state == RiderStateE::SLIDES || r.m_state == RiderStateE::LIES )
                pose = RiderPoseE::LIMP;
            else if ( r.m_state == RiderStateE::RISES )
                pose = r.m_timer < 0.55f ? RiderPoseE::CROUCH : RiderPoseE::STOOP;
            else if ( r.m_state == RiderStateE::SHAKES && r.m_timer > 0.0f )
                pose = std::fmod( r.m_timer, 0.4f ) < 0.2f ? RiderPoseE::FIST : RiderPoseE::SHAKE;
            Look look = r.m_look;
            if ( r.m_helmeted )
            {
                look.m_headColor = r.m_helmet;
                look.m_key = hash64( look.m_key + r.m_helmet.r );
            }
            const Mesh *figure = figureMesh( look, dist,
                                             static_cast<uint8_t>( FigureThrown + 2 * static_cast<int>( pose ) +
                                                                   ( r.m_helmeted ? 1 : 0 ) ) );
            if ( !figure ) continue;
            // Turning about the middle of the body, as a walker who was knocked over does.
            Pose p = roadPose( track, r.m_s, r.m_x, r.m_yaw );
            shadows.push_back( { p, 0.55f, r.upright() ? 0.5f : 1.3f } );
            p.m_pos.m_x += static_cast<double>( p.m_up.x * r.m_h );
            p.m_pos.m_y += static_cast<double>( p.m_up.y * r.m_h );
            p.m_pos.m_z += static_cast<double>( p.m_up.z * r.m_h );
            const Matrix m = MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.0f, -0.9f, 0.0f ), MatrixRotateX( r.m_angle ) ),
                                             basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( p.m_pos, origin ) ) );
            setF( s, "pedStride", r.m_stride );
            DrawMesh( *figure, m_material, m );
        }
        setF( s, "pedStride", 0.0f );
        // The pieces that flew off.
        for ( const Debris &d : in.m_traffic->m_debris )
        {
            Pose p = roadPose( track, d.m_s, d.m_x, d.m_angle );
            p.m_pos.m_x += static_cast<double>( p.m_up.x * d.m_h );
            p.m_pos.m_y += static_cast<double>( p.m_up.y * d.m_h );
            p.m_pos.m_z += static_cast<double>( p.m_up.z * d.m_h );
            const float tumble = d.m_h > 0.06f ? d.m_angle : 0.0f;
            DrawMesh( models.m_debris[d.m_kind % models.m_debris.size()], m_material,
                      MatrixMultiply( MatrixRotateX( tumble ), poseMatrix( p, origin ) ) );
        }
        for ( const auto &[mesh, matrices] : works ) drawMany( *mesh, matrices );
    }
    if ( in.m_pedestrians )
    {
        // The people on foot: one draw each, the limbs swung by the shader (near ones only); a blob shadow under them.
        setF( s, "objectShade", 1.0f );
        for ( const Walker &w : in.m_pedestrians->m_walkers )
        {
            const double dist = w.m_s - playerS;
            if ( dist > ViewDistance || dist < -static_cast<double>( in.m_behind ) ) continue;
            const bool far = std::abs( dist ) > PedestrianFar;
            const Mesh *figure = figureMesh( w.m_look, dist, w.m_ride );
            if ( !figure ) continue;   // its figure is built in a later frame
            Matrix m;
            if ( w.m_state == WalkerStateE::TUMBLE || w.m_state == WalkerStateE::LIE )
            {
                // Knocked over: turning about the middle of the body, then lying still.
                const Pose &q = w.m_pose;
                m = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( w.m_scaleX, w.m_scaleY, w.m_scaleX ),
                                                                    MatrixTranslate( 0.0f, -0.9f * w.m_scaleY, 0.0f ) ),
                                                    MatrixRotateX( w.m_angle ) ),
                                    basisMatrix( q.m_left, q.m_up, q.m_forward, relativeTo( q.m_pos, origin ) ) );
                if ( w.m_state == WalkerStateE::LIE )
                    shadows.push_back( { Pose{ Vec3d{ q.m_pos.m_x - static_cast<double>( q.m_up.x * 0.1f ),
                                                      q.m_pos.m_y - static_cast<double>( q.m_up.y * 0.1f ),
                                                      q.m_pos.m_z - static_cast<double>( q.m_up.z * 0.1f ) },
                                               q.m_left, q.m_up, q.m_forward },
                                         0.5f, 1.5f } );
            }
            else
            {
                Pose p = roadPose( track, w.m_s, w.m_x, w.m_yaw );
                p.m_pos.m_x += static_cast<double>( p.m_up.x * w.m_lift );
                p.m_pos.m_y += static_cast<double>( p.m_up.y * w.m_lift );
                p.m_pos.m_z += static_cast<double>( p.m_up.z * w.m_lift );
                m = basisMatrix( Vector3Scale( p.m_left, w.m_scaleX ), Vector3Scale( p.m_up, w.m_scaleY ),
                                 Vector3Scale( p.m_forward, w.m_scaleX ), relativeTo( p.m_pos, origin ) );
                shadows.push_back( { p, 0.55f * w.m_scaleX, 0.5f * w.m_scaleX } );
            }
            setF( s, "pedStride", far ? 0.0f : w.m_stride );
            DrawMesh( *figure, m_material, m );
        }
        setF( s, "pedStride", 0.0f );
    }
    if ( in.m_players )
    {
        // The players of the games beside the villages: the same walking figures, limbs swung by the shader; the balls.
        setF( s, "objectShade", 1.0f );
        for ( const PlayGame &g : in.m_players->m_games )
        {
            for ( const Player &pl : g.m_players )
            {
                const double dist = pl.m_s - playerS;
                if ( dist > ViewDistance || dist < -static_cast<double>( in.m_behind ) ) continue;
                const bool far = std::abs( dist ) > PedestrianFar;
                const Mesh *figure = figureMesh( pl.m_look, dist, 0 );
                if ( !figure ) continue;   // its figure is built in a later frame
                Pose p = roadPose( track, pl.m_s, pl.m_x, pl.m_yaw );
                const float lift = playLift( g.m_patch, pl.m_s, pl.m_x );
                p.m_pos.m_x += static_cast<double>( p.m_up.x * lift );
                p.m_pos.m_y += static_cast<double>( p.m_up.y * lift );
                p.m_pos.m_z += static_cast<double>( p.m_up.z * lift );
                const Matrix m = basisMatrix( Vector3Scale( p.m_left, pl.m_scale ), Vector3Scale( p.m_up, pl.m_scale ),
                                              Vector3Scale( p.m_forward, pl.m_scale ), relativeTo( p.m_pos, origin ) );
                shadows.push_back( { p, 0.55f * pl.m_scale, 0.5f * pl.m_scale } );
                setF( s, "pedStride", far ? 0.0f : pl.m_stride );
                DrawMesh( *figure, m_material, m );
            }
            setF( s, "pedStride", 0.0f );
            const PlayBall &b = g.m_ball;
            if ( !b.m_shown || b.m_s - playerS > 400.0 || b.m_s - playerS < -static_cast<double>( in.m_behind ) ) continue;
            Pose        p = roadPose( track, b.m_s, b.m_x, 0.0f );
            const float lift = playLift( g.m_patch, b.m_s, b.m_x ) + b.m_h;
            p.m_pos.m_x += static_cast<double>( p.m_up.x * lift );
            p.m_pos.m_y += static_cast<double>( p.m_up.y * lift );
            p.m_pos.m_z += static_cast<double>( p.m_up.z * lift );
            DrawMesh( ballMesh( g.m_patch.m_ball ), m_material, basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( p.m_pos, origin ) ) );
        }
    }
    if ( in.m_critters )
    {
        // The free dogs: lying, or standing in two halves whose legs swing about their own hips while it runs.
        setF( s, "objectShade", 1.0f );
        for ( const Dog &d : in.m_critters->m_dogs )
        {
            const double dist = d.m_s - playerS;
            if ( dist > 260.0 || dist < -static_cast<double>( in.m_behind ) ) continue;
            Pose p = roadPose( track, d.m_s, d.m_x, d.m_yaw );
            p.m_pos.m_x += static_cast<double>( p.m_up.x * d.m_spot.m_lift );
            p.m_pos.m_y += static_cast<double>( p.m_up.y * d.m_spot.m_lift );
            p.m_pos.m_z += static_cast<double>( p.m_up.z * d.m_spot.m_lift );
            shadows.push_back( { p, 0.3f, 0.7f } );
            if ( !d.m_stands )
            {
                DrawMesh( dogMesh( d.m_spot.m_coat, 0 ), m_material,
                          basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( p.m_pos, origin ) ) );
                continue;
            }
            setF( s, "pedStride", d.m_stride );
            for ( int part = 1; part <= 2; ++part )
            {
                const Vec3d at{ p.m_pos.m_x + static_cast<double>( p.m_forward.x * ( part == 1 ? 0.26f : -0.24f ) ),
                                p.m_pos.m_y + static_cast<double>( p.m_forward.y * ( part == 1 ? 0.26f : -0.24f ) ),
                                p.m_pos.m_z + static_cast<double>( p.m_forward.z * ( part == 1 ? 0.26f : -0.24f ) ) };
                DrawMesh( dogMesh( d.m_spot.m_coat, part ), m_material,
                          basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( at, origin ) ) );
            }
            setF( s, "pedStride", 0.0f );
        }
    }
    if ( in.m_roamers )
    {
        // The parks' animals: standing or grazing as one, on the move in two halves whose legs swing as a dog's do.
        setF( s, "objectShade", 1.0f );
        for ( const RoamGroup &g : in.m_roamers->m_groups )
            for ( const Roamer &a : g.m_animals )
            {
                const double dist = a.m_s - playerS;
                if ( dist > 650.0 || dist < -static_cast<double>( in.m_behind ) ) continue;
                Pose p = roadPose( track, a.m_s, a.m_x, a.m_yaw );
                p.m_pos.m_x += static_cast<double>( p.m_up.x * a.m_lift );
                p.m_pos.m_y += static_cast<double>( p.m_up.y * a.m_lift );
                p.m_pos.m_z += static_cast<double>( p.m_up.z * a.m_lift );
                const float   k = a.m_scale;
                const Vector3 left = Vector3Scale( p.m_left, k ), up = Vector3Scale( p.m_up, k ),
                              ahead = Vector3Scale( p.m_forward, k );
                const bool      walking = a.m_speed > 0.05f;
                const RoamMesh &whole = roamMesh( g.m_species, !walking && g.m_gait == GaitE::GRAZE ? 3 : 0 );
                shadows.push_back( { p, whole.m_width * k, whole.m_length * k } );
                if ( !walking )
                {
                    DrawMesh( whole.m_mesh, m_material, basisMatrix( left, up, ahead, relativeTo( p.m_pos, origin ) ) );
                    continue;
                }
                setF( s, "pedStride", a.m_stride );
                for ( int part = 1; part <= 2; ++part )
                {
                    const RoamMesh &half = roamMesh( g.m_species, part );
                    const float     z = half.m_legZ * k;
                    const Vec3d     at{ p.m_pos.m_x + static_cast<double>( p.m_forward.x * z ),
                                        p.m_pos.m_y + static_cast<double>( p.m_forward.y * z ),
                                        p.m_pos.m_z + static_cast<double>( p.m_forward.z * z ) };
                    DrawMesh( half.m_mesh, m_material, basisMatrix( left, up, ahead, relativeTo( at, origin ) ) );
                }
                setF( s, "pedStride", 0.0f );
            }
    }
    if ( in.m_fieldWork )
    {
        // The work on the fields: where each machine is follows from the time alone.
        setF( s, "objectShade", 1.0f );
        for ( const WorkJob &job : in.m_fieldWork->jobs() )
            for ( int which = 0; which < job.m_line.m_count; ++which )
            {
                WorkPose w;
                if ( !workPose( job.m_area, job.m_line, which, in.m_workTime, w ) ) continue;
                const double dist = w.m_s - playerS;
                if ( dist > FieldWorkSight || dist < -static_cast<double>( in.m_behind ) ) continue;
                const long segment = static_cast<long>( w.m_s / SegmentLength );
                Pose       p = roadPose( track, w.m_s, w.m_x, w.m_yaw );
                p.m_pos.m_y = track.pointAt( w.m_s, 0.0f, 0.0f ).m_y + static_cast<double>( farmLift( track, segment, w.m_x ) );
                const bool walks = job.m_line.m_machine >= MachineE::OX_PLOUGH;
                p.m_pos.m_y += static_cast<double>( workLift( job.m_line.m_machine ) );
                if ( walks )   // those on foot and hoof bob as they go
                    p.m_pos.m_y += 0.025 * std::abs( std::sin( static_cast<double>( w.m_driven ) * 4.0 + which ) );
                const Matrix m = basisMatrix( p.m_left, p.m_up, p.m_forward, relativeTo( p.m_pos, origin ) );
                const bool   far = std::abs( dist ) > 90.0;
                shadows.push_back( { p, job.m_line.m_machine == MachineE::COMBINE ? 1.8f : 0.9f, 2.2f } );
                setF( s, "wheelRoll", w.m_driven + 0.001f );
                DrawMesh( machineMesh( job, which + static_cast<int>( job.m_area.m_hash % 7u ), far ), m_material, m );
                setF( s, "wheelRoll", 0.0f );
                // A combine's reel turns.
                if ( const WorkReel reel = workReel( job.m_line.m_machine ); reel.m_radius > 0.0f && !far )
                    DrawMesh( reelMesh( job.m_line.m_machine ), m_material,
                              MatrixMultiply( MatrixMultiply( MatrixRotateX( w.m_driven / reel.m_radius * 1.6f ),
                                                              MatrixTranslate( reel.m_at.x, reel.m_at.y, reel.m_at.z ) ),
                                              m ) );
                const float earth = workEarthFrom( job.m_line.m_machine, job.m_line.m_implement );
                const float done = std::min( 14.0f, w.m_straight );
                if ( earth > 0.0f && done > 0.5f )
                {
                    const Vector3 back = Vector3Add( relativeTo( p.m_pos, origin ), Vector3Scale( p.m_forward, -earth ) );
                    DrawMesh( workExtraMesh( workWidth( job.m_line.m_machine, job.m_line.m_implement ) ), m_material,
                              basisMatrix( p.m_left, p.m_up, Vector3Scale( p.m_forward, done ), back ) );
                }
                // Gulls after the harrow and the plough: low over the turned earth.
                if ( job.m_line.m_implement == ImplementE::HARROW || job.m_line.m_implement == ImplementE::PLOUGH )
                    for ( int i = 0; i < 4; ++i )
                    {
                        const float t = static_cast<float>( in.m_workTime ) * ( 0.9f + 0.17f * i ) + 1.7f * i;
                        Vector3     at = relativeTo( p.m_pos, origin );
                        at = Vector3Add( at, Vector3Scale( p.m_forward, -5.0f - 1.6f * i + 1.5f * std::sin( t ) ) );
                        at = Vector3Add( at, Vector3Scale( p.m_left, 1.8f * std::cos( t * 1.3f ) ) );
                        at.y += 1.3f + 0.5f * std::sin( t * 2.1f );
                        DrawMesh( workExtraMesh( 0.0f ), m_material, basisMatrix( p.m_left, p.m_up, p.m_forward, at ) );
                    }
            }
    }
    for ( const PoliceDraw &c : in.m_police )
    {
        if ( c.m_s - playerS > ViewDistance || c.m_model < 0 ||
             c.m_model >= static_cast<int>( models.m_traffic.size() ) )
            continue;
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( c.m_model )];
        const Pose          p = roadPose( track, c.m_s, c.m_x, c.m_yaw );
        const Matrix        m = poseMatrix( p, origin );
        if ( const float k = solid( p, c.m_s, vm.m_width, vm.m_length, 1.6f ); k < 1.0f )
        {
            veiled.push_back( { &vehicleMesh( vm, false ), m, k } );
            shadows.push_back( { p, vm.m_width, vm.m_length } );
            continue;
        }
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, c.m_s ) );
        setF( s, "wheelRoll", static_cast<float>( std::fmod( c.m_s, 4096.0 ) ) + 0.001f );
        DrawMesh( vehicleMesh( vm, std::abs( c.m_s - playerS ) > CarFar ), m_material, m );
        setF( s, "wheelRoll", 0.0f );
        if ( c.m_flash >= 0 )
            DrawMesh( models.m_policeFlash[static_cast<size_t>( flashMesh( vm.m_lamps, c.m_flash & 1 ) )], m_material,
                      MatrixMultiply( MatrixTranslate( vm.m_light.x, vm.m_light.y, vm.m_light.z ), m ) );
        if ( std::abs( c.m_s - playerS ) < 90.0 )
        {   // A patrol car's plate, the same all chase long while it stays at one place.
            const BiomeE at = track.stageBiome( track.stageAt( c.m_s ) );
            if ( const Mesh *mesh = m_plateCache.mesh( 0x90000u + static_cast<uint64_t>( c.m_model ), at, PlateKindE::CAR,
                                                       true, std::abs( c.m_s - playerS ) < PlateNear, m_plateYear ) )
                DrawMesh( *mesh, m_material,
                          MatrixMultiply( MatrixTranslate( 0.0f, 0.5f, -( vm.m_length * 0.5f + 0.02f ) ), m ) );
        }
        shadows.push_back( { p, vm.m_width, vm.m_length } );
    }
    for ( const CarDraw &c : in.m_cars )
    {
        if ( c.m_alpha < 1.0f || c.m_s - playerS > ViewDistance ) continue;
        const Pose p = roadPose( track, c.m_s, c.m_x, c.m_yaw );
        if ( const float k = solid( p, c.m_s, carSpec( c.m_car ).m_width, carSpec( c.m_car ).m_length, 1.3f ); k < 1.0f )
        {
            const Matrix at = poseMatrix( p, origin );
            veiled.push_back( { c.m_mesh ? c.m_mesh : &models.playerCar( c.m_car, c.m_paint, false ),
                                c.m_lean == 0.0f ? at : MatrixMultiply( MatrixRotateZ( c.m_lean ), at ), k } );
            shadows.push_back( { p, carSpec( c.m_car ).m_width, carSpec( c.m_car ).m_length } );
            continue;
        }
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, c.m_s ) );
        // A rival, a local hero, a thief: its wheels turn as it rolls.
        setF( s, "wheelRoll", static_cast<float>( std::fmod( c.m_s, 4096.0 ) ) + 0.001f );
        const bool   far = std::abs( c.m_s - playerS ) > CarFar;
        const Matrix at = poseMatrix( p, origin );
        DrawMesh( c.m_mesh ? *c.m_mesh : models.playerCar( c.m_car, c.m_paint, far ), m_material,
                  c.m_lean == 0.0f ? at : MatrixMultiply( MatrixRotateZ( c.m_lean ), at ) );
        setF( s, "wheelRoll", 0.0f );
        shadows.push_back( { p, carSpec( c.m_car ).m_width, carSpec( c.m_car ).m_length } );
    }
    if ( in.m_player && in.m_drawPlayer )
    {
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, in.m_player->m_s ) );
        // The dirt it has gathered, from its sills up.
        setF( s, "grime", in.m_grime );
        setV3( s, "grimeColor", linearRgb( in.m_grimeColor ) );
        setF( s, "grimeBase", relativeTo( playerPose.m_pos, origin ).y );
        // And the splashes behind its wheels, in the vehicle's own space.
        {
            const CarSpec &spec = in.m_player->m_spec;
            setSplash( s, spec.m_sled ? 0.0f : in.m_splash, spec.m_length * ( spec.m_bike ? 0.33f : 0.3f ),
                       -spec.m_length * ( spec.m_bike ? 0.33f : 0.3f ), spec.m_bike ? 0.0f : 0.5f * spec.m_width );
        }
        if ( models.m_bike.m_on )
        {
            drawBike( models.m_bike, *in.m_player, poseMatrix( playerPose, origin ), in.m_saddle, in.m_pillion,
                      in.m_greeting, m_material );
        }
        else if ( models.m_liveryBody.vaoId && models.m_liveryWheel.vaoId )
        {
            // The body pitches and rolls on its springs; the wheels stay on the road, turn as the car rolls, and the
            // front ones steer.
            const PlayerCar &pc = *in.m_player;
            DrawMesh( models.m_liveryBody, m_material, poseMatrix( playerPose, origin ) );
            setSplash( s, 0.0f, 0.0f, 0.0f, 0.0f );
            const Matrix wheels = poseMatrix( pc.pose( track, false ), origin );
            const float  r = std::max( 0.1f, models.m_liveryWheelAt[0].y );
            const float  turn = static_cast<float>( std::fmod( pc.m_s, static_cast<double>( Tau * r ) ) ) / r;
            const float  steer =
                -pc.m_steer * 0.42f * ( 1.0f - 0.6f * std::min( 1.0f, pc.m_speed / std::max( 1.0f, pc.m_spec.m_topSpeed ) ) );
            for ( int axle = 0; axle < 2; ++axle )
                for ( float side : { 1.0f, -1.0f } )
                {
                    const Vector3 at = models.m_liveryWheelAt[static_cast<size_t>( axle )];
                    Matrix m = MatrixMultiply( MatrixRotateX( side > 0.0f ? turn : -turn ),
                                               MatrixRotateY( ( side > 0.0f ? 0.0f : PI ) + ( axle == 0 ? steer : 0.0f ) ) );
                    m = MatrixMultiply( m, MatrixTranslate( side * at.x, at.y, at.z ) );
                    DrawMesh( models.m_liveryWheel, m_material, MatrixMultiply( m, wheels ) );
                }
        }
        else
        {
            DrawMesh( models.m_livery.vaoId ? models.m_livery : models.playerCar( in.m_car, in.m_paint, false ), m_material,
                      poseMatrix( playerPose, origin ) );
        }
        setSplash( s, 0.0f, 0.0f, 0.0f, 0.0f );
        setF( s, "grime", 0.0f );
        if ( in.m_stickers ) DrawMesh( *in.m_stickers, m_material, poseMatrix( playerPose, origin ) );
        if ( models.m_bike.m_on && models.m_bike.m_sled )
        {
            // No number plate on the ice.
        }
        else if ( models.m_playerPlate.vertexCount && models.m_bike.m_on )
        {
            // A narrow plate under the tail lamp.
            const Vector3 tail = twoShape( in.m_player->m_spec.m_two ).m_tail;
            DrawMesh( models.m_playerPlate, m_material,
                      MatrixMultiply( MatrixMultiply( MatrixScale( 0.42f, 0.85f, 1.0f ),
                                                      MatrixTranslate( 0.0f, tail.y - 0.13f, tail.z - 0.03f ) ),
                                      poseMatrix( playerPose, origin ) ) );
        }
        else if ( models.m_playerPlate.vertexCount )
        {
            // The home country's plate on the tail.
            Pose        plate = playerPose;
            const float back = in.m_player->m_spec.m_length * 0.5f + 0.02f;
            plate.m_pos.m_x -= static_cast<double>( playerPose.m_forward.x * back - playerPose.m_up.x * 0.42f );
            plate.m_pos.m_y -= static_cast<double>( playerPose.m_forward.y * back - playerPose.m_up.y * 0.42f );
            plate.m_pos.m_z -= static_cast<double>( playerPose.m_forward.z * back - playerPose.m_up.z * 0.42f );
            DrawMesh( models.m_playerPlate, m_material, poseMatrix( plate, origin ) );
        }
    }
    if ( in.m_other )
    {
        const PlayerCar &pc = *in.m_other;
        const Pose       pose = pc.pose( track );
        const Matrix     at = poseMatrix( pose, origin );
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, pc.m_s ) );
        if ( in.m_otherDress && in.m_otherDress->m_bike.m_on )
        {
            otherBike = solid( pose, pc.m_s, pc.m_spec.m_width, pc.m_spec.m_length, 1.7f );
            if ( otherBike >= 1.0f ) drawBike( in.m_otherDress->m_bike, pc, at, false, false, false, m_material );
        }
        else
        {
            const Mesh &body = in.m_otherDress && in.m_otherDress->m_livery.vaoId
                                   ? in.m_otherDress->m_livery
                                   : models.playerCar( in.m_otherCar, in.m_otherPaint, false );
            const float k = solid( pose, pc.m_s, pc.m_spec.m_width, pc.m_spec.m_length, 1.3f );
            if ( k < 1.0f )
                veiled.push_back( { &body, at, k } );
            else
                DrawMesh( body, m_material, at );
        }
        const float h = static_cast<float>( pc.m_y - roadPose( track, pc.m_s, pc.m_x, 0.0f ).m_pos.m_y );
        const float k = 1.0f / ( 1.0f + std::max( 0.0f, h ) * 0.2f );
        shadows.push_back( { roadPose( track, pc.m_s, pc.m_x, pc.m_yawVisual + pc.m_spin ), pc.m_spec.m_width * k,
                             pc.m_spec.m_length * k } );
    }
    setF( s, "objectShade", 1.0f );
    if ( in.m_player )
    {
        // The shadow stays on the road while the car flies, and shrinks.
        const PlayerCar &pc = *in.m_player;
        Pose             p = roadPose( track, pc.m_s, pc.m_x, pc.m_yawVisual + pc.m_spin );
        const float      h = static_cast<float>( pc.m_y - p.m_pos.m_y );
        const float      k = 1.0f / ( 1.0f + std::max( 0.0f, h ) * 0.2f );
        shadows.push_back( { p, pc.m_spec.m_width * k, pc.m_spec.m_length * k } );
    }

    rlDisableDepthMask();
    std::vector<Matrix> shadowMatrices;
    for ( const Shadow &sh : shadows )
    {
        const Vector3 pos = Vector3Add( relativeTo( sh.m_pose.m_pos, origin ), Vector3Scale( sh.m_pose.m_up, 0.06f ) );
        shadowMatrices.push_back( basisMatrix( Vector3Scale( sh.m_pose.m_left, sh.m_w * 0.98f ), sh.m_pose.m_up,
                                               Vector3Scale( sh.m_pose.m_forward, sh.m_l * 0.92f ), pos ) );
    }
    // They only darken: the alpha the mirror pass reads stays (else the dry road under every vehicle mirrors it).
    rlDrawRenderBatchActive();
    rlSetBlendFactorsSeparate( RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO, RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD );
    BeginBlendMode( BLEND_CUSTOM_SEPARATE );
    drawMany( models.m_shadow, shadowMatrices );
    // Ghosts: see-through, after everything solid (and likewise leaving the alpha).
    for ( const CarDraw &c : in.m_cars )
    {
        if ( c.m_alpha >= 1.0f ) continue;
        setF( s, "objectAlpha", c.m_alpha );
        setF( s, "objectShade", 1.0f );
        const Matrix at = poseMatrix( roadPose( track, c.m_s, c.m_x, c.m_yaw ), origin );
        DrawMesh( c.m_mesh ? *c.m_mesh : models.playerCar( c.m_car, c.m_paint, false ), m_material,
                  c.m_lean == 0.0f ? at : MatrixMultiply( MatrixRotateZ( c.m_lean ), at ) );
    }
    for ( const Veiled &v : veiled )
    {
        setF( s, "objectAlpha", v.m_alpha );
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, playerS ) );
        DrawMesh( *v.m_mesh, m_material, v.m_at );
    }
    if ( otherBike < 1.0f )
    {
        setF( s, "objectAlpha", otherBike );
        setF( s, "objectShade", 1.0f - 0.8f * inTunnel( track, playerS ) );
        drawBike( in.m_otherDress->m_bike, *in.m_other, poseMatrix( in.m_other->pose( track ), origin ), false, false, false,
                  m_material );
    }
    // The glass of undersea tunnels: tinted panes, shiny, seen through.
    setF( s, "objectAlpha", 0.24f );
    setF( s, "objectShade", 1.0f );
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            if ( !c.m_glass.vertexCount || !seen( c ) ) continue;
            const Vector3 o = relativeTo( c.m_origin, origin );
            DrawMesh( c.m_glass, m_material, MatrixTranslate( o.x, o.y, o.z ) );
        }
    // The tide over a causeway: muddy water, seen through where it is shallow, so that the lanes stay readable.
    setF( s, "objectAlpha", 0.6f );
    if ( in.m_world )
        for ( const Chunk &c : in.m_world->chunks() )
        {
            if ( !c.m_tide.vertexCount || !seen( c ) ) continue;
            const Vector3 o = relativeTo( c.m_origin, origin );
            const float   level = c.m_tideStage == in.m_tideStage ? in.m_tideLevel : TideLow;
            DrawMesh( c.m_tide, m_material, MatrixTranslate( o.x, o.y + level, o.z ) );
        }
    setF( s, "objectAlpha", 1.0f );
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableDepthMask();

    drawParticles( in, cam, origin );
    rlEnableBackfaceCulling();
    EndMode3D();
    rlActiveTextureSlot( ShadowSlot );
    rlDisableTexture();
    rlActiveTextureSlot( 0 );
}

void Renderer::drawParticles( const SceneInput &in, const CameraView &cam, const Vec3d &origin )
{
    const Shader      &s = m_particle.m_shader;
    const Environment &e = in.m_env;
    const Vector3      fwd = Vector3Normalize( cam.m_forward );
    const Vector3      right = Vector3Normalize( Vector3CrossProduct( fwd, cam.m_up ) );
    const Vector3      up = Vector3CrossProduct( right, fwd );

    auto billboard = [&]( Vector3 c, float size, Color col )
    {
        const Vector3 r = Vector3Scale( right, size ), u = Vector3Scale( up, size );
        quad( Vector3Subtract( Vector3Subtract( c, r ), u ), Vector3Add( Vector3Subtract( c, r ), u ),
              Vector3Add( Vector3Add( c, r ), u ), Vector3Subtract( Vector3Add( c, r ), u ), col );
    };
    auto ribbon = [&]( Vector3 a, Vector3 b, float width, Color col )
    {
        const Vector3 dir = Vector3Subtract( b, a );
        Vector3       side = Vector3CrossProduct( dir, a );
        const float   len = Vector3Length( side );
        if ( len < 1e-6f ) return;
        side = Vector3Scale( side, width * 0.5f / len );
        quad( Vector3Add( a, side ), Vector3Subtract( a, side ), Vector3Subtract( b, side ), Vector3Add( b, side ),
              col );
    };

    rlDisableDepthMask();
    BeginShaderMode( s );
    setV3( s, "camPos", Vector3{ 0, 0, 0 } );
    setV3( s, "fogColor", linearRgb( e.m_fogColor ) );
    setF( s, "fogDensity", e.m_fogDensity );
    rlSetTexture( rlGetTextureIdDefault() );
    // Everything here leaves the alpha the mirror pass reads as it is (the ground's alpha says how much it mirrors; a
    // plain blend would make the dry road mirror, rippling, wherever smoke, dust, rain or a glow lies over it).
    auto keepAlpha = [&]()
    {
        rlDrawRenderBatchActive();
        rlSetBlendFactorsSeparate( RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO, RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD );
        BeginBlendMode( BLEND_CUSTOM_SEPARATE );
    };
    auto addKeepAlpha = [&]()
    {
        rlDrawRenderBatchActive();
        rlSetBlendFactorsSeparate( RL_SRC_ALPHA, RL_ONE, RL_ZERO, RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD );
        BeginBlendMode( BLEND_CUSTOM_SEPARATE );
    };
    keepAlpha();
    // The ground drops away with distance (the world's vertex shader does it there; here it is done for these).
    auto bent = [&]( const Vec3d &p )
    {
        Vector3 v = relativeTo( p, origin );
        v.y -= Bend * ( v.x * v.x + v.z * v.z );
        return v;
    };

    // The lanes the snow ploughs have cleared, under the tyres' marks.
    if ( in.m_traffic && in.m_slush > 0.0f && !in.m_traffic->m_cleared.empty() )
    {
        setF( s, "intensity", 1.0f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        drawCleared( in.m_traffic->m_cleared, *in.m_track, in.m_player ? in.m_player->m_s : 0.0, in.m_slush,
                     lerpf( 0.3f, 1.0f, smoothstepf( -6.0f, 15.0f, e.m_sunElevation ) ),
                     [&]( const Vec3d &a, const Vec3d &b, const Vec3d &c, const Vec3d &d, Color col )
                     { quad( bent( a ), bent( b ), bent( c ), bent( d ), col ); } );
        rlEnd();
        rlDrawRenderBatchActive();
    }

    // The tyres' marks on the road and their ruts in snow and sand, fading at the end of their forty seconds.
    if ( in.m_skids && !in.m_skids->empty() )
    {
        setF( s, "intensity", 1.0f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        for ( const SkidMark &k : *in.m_skids )
        {
            const Vector3 a = bent( k.m_a ), b = bent( k.m_b );
            if ( a.x * a.x + a.z * a.z > 250000.0f ) continue;   // beyond 500 m
            const float age = in.m_time - k.m_born;
            Color       col = k.m_color;
            col.a = static_cast<unsigned char>( static_cast<float>( col.a ) * ( 1.0f - smoothstepf( 25.0f, 40.0f, age ) ) );
            quad( Vector3Add( a, k.m_across ), Vector3Add( b, k.m_across ), Vector3Subtract( b, k.m_across ),
                  Vector3Subtract( a, k.m_across ), col );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }

    // Smoke and dust.
    setF( s, "intensity", 1.0f );
    setF( s, "roundSprite", 1.0f );
    rlBegin( RL_QUADS );
    if ( in.m_particles )
    {
        for ( const Particle &p : in.m_particles->items() )
        {
            if ( p.m_glow > 1.0f ) continue;
            const float t = p.m_life / p.m_maxLife;
            Color       c = p.m_color;
            c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * ( 1.0f - t ) *
                                              std::min( 1.0f, p.m_life * 8.0f ) );
            billboard( relativeTo( p.m_pos, origin ), p.m_size, c );
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();

    // Birds over the land: each a small body and two bent wings, beating (the big ones soar).
    if ( !in.m_flocks.empty() )
    {
        setF( s, "intensity", 1.0f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        for ( const FlockDraw &f : in.m_flocks )
        {
            const Vector3 centre = bent( f.m_centre );
            if ( centre.x * centre.x + centre.z * centre.z > 810000.0f ) continue;   // beyond 900 m
            const float chord = 0.38f * f.m_wings;
            for ( int i = 0; i < f.m_birds; ++i )
            {
                const float   fi = static_cast<float>( i );
                const float   r = f.m_radius * ( 0.45f + 0.55f * ( fi * 0.618f - std::floor( fi * 0.618f ) ) );
                const float   a = f.m_phase + fi * 2.4f + in.m_time * 7.0f / r;
                const Vector3 radial = { std::cos( a ), 0.0f, std::sin( a ) }, ahead = { -std::sin( a ), 0.0f, std::cos( a ) };
                Vector3       body = Vector3Add( centre, Vector3Scale( radial, r ) );
                body.y += 3.0f * std::sin( in.m_time * 0.4f + fi * 1.3f ) + fi * 0.7f;
                const float beat = f.m_wings > 1.0f ? 1.6f : 9.0f;
                const float flap = std::sin( in.m_time * beat + fi * 2.1f ) * 0.45f * f.m_wings;
                skyBird( body, ahead, radial, chord, f.m_wings, flap, f.m_color, quad );
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }

    // Birds that sit on the road and fly up when the car comes: pecking while they sit, the wings beating when they fly.
    if ( in.m_critters && !in.m_critters->m_flocks.empty() )
    {
        setF( s, "intensity", 1.0f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        for ( const Flock &f : in.m_critters->m_flocks )
        {
            const BirdLook look = birdLook( f.m_kind );
            for ( const Bird &b : f.m_birds )
            {
                const Vector3 body = bent( b.m_pos );
                if ( body.x * body.x + body.z * body.z > 360000.0f ) continue;   // beyond 600 m
                const Vector3 lift = { 0.0f, 1.0f, 0.0f };
                Vector3       dir = b.m_up ? b.m_dir : Vector3Normalize( Vector3{ b.m_dir.x, 0.0f, b.m_dir.z } );
                Vector3       across = Vector3CrossProduct( dir, lift );
                if ( Vector3LengthSqr( across ) < 1e-4f ) across = Vector3{ 1.0f, 0.0f, 0.0f };
                across = Vector3Normalize( across );
                if ( !b.m_up )
                {
                    // Sitting: the body a little above the ground, the head dipping to peck now and then.
                    const float   bob = std::max( 0.0f, std::sin( in.m_time * 4.0f + b.m_flight.m_phase ) );
                    const Vector3 c = Vector3Add( body, Vector3Scale( lift, 0.45f * look.m_length ) );
                    birdShape( c, dir, across, look.m_length, look.m_wing, 0.0f, true, bob, look.m_color, quad );
                    continue;
                }
                const BirdWingE tips = f.m_kind == BirdKindE::GULL    ? BirdWingE::POINTED
                                       : f.m_kind == BirdKindE::CROW  ? BirdWingE::FINGERED
                                                                      : BirdWingE::ROUND;
                birdShape( body, dir, across, look.m_length, look.m_wing, b.m_flap, false, 0.0f, look.m_color, quad, tips );
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }

    // Sparks and flames: bright, additive.
    addKeepAlpha();
    setF( s, "intensity", 6.0f );
    setF( s, "roundSprite", 1.0f );
    rlBegin( RL_QUADS );
    if ( in.m_particles )
    {
        for ( const Particle &p : in.m_particles->items() )
        {
            if ( p.m_glow <= 1.0f ) continue;
            const float t = p.m_life / p.m_maxLife;
            Color       c = p.m_color;
            c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * ( 1.0f - t ) );
            const Vector3 pos = relativeTo( p.m_pos, origin );
            if ( p.m_streak )
                ribbon( pos, Vector3Subtract( pos, Vector3Scale( p.m_vel, 0.03f ) ), p.m_size, c );
            else
                billboard( pos, p.m_size, c );
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    // The lamps that are on (brake lights, indicators): a glow over each. And at night the light the traffic's
    // headlights throw on the road ahead.
    if ( !in.m_glows.empty() || !in.m_pools.empty() )
    {
        setF( s, "intensity", 2.4f );
        setF( s, "roundSprite", 1.0f );
        rlBegin( RL_QUADS );
        for ( const GlowDraw &g : in.m_glows ) billboard( bent( g.m_pos ), g.m_size, g.m_color );
        rlEnd();
        rlDrawRenderBatchActive();
        setF( s, "intensity", 1.0f );
        rlBegin( RL_QUADS );
        for ( const LightPool &p : in.m_pools )
        {
            const Vector3 m = bent( p.m_pos );
            const auto    a = static_cast<unsigned char>( 46.0f * p.m_strength );
            quad( Vector3Subtract( Vector3Subtract( m, p.m_along ), p.m_across ),
                  Vector3Add( Vector3Subtract( m, p.m_along ), p.m_across ),
                  Vector3Add( Vector3Add( m, p.m_along ), p.m_across ),
                  Vector3Subtract( Vector3Add( m, p.m_along ), p.m_across ), Color{ 255, 232, 186, a } );
        }
        // On a wet road a vehicle's lamps lie mirrored in it: a streak from under each towards the eye, longer the
        // higher the lamp.
        const float wet = smoothstepf( 0.15f, 0.6f, e.m_rain );
        if ( wet > 0.0f )
            for ( const GlowDraw &g : in.m_glows )
            {
                if ( g.m_height <= 0.0f ) continue;
                Vec3d foot = g.m_pos;
                foot.m_y -= static_cast<double>( g.m_height ) - 0.05;
                const Vector3 b = bent( foot );
                Vector3       to = { -b.x, 0.0f, -b.z };   // towards the eye (the camera sits at the origin)
                const float   d = Vector3Length( to );
                if ( d < 2.0f || d > 300.0f ) continue;
                to = Vector3Scale( to, 1.0f / d );
                const float   len = std::min( 0.5f * d, 1.5f + 3.0f * g.m_height + 4.0f * wet );
                const Vector3 along = Vector3Scale( to, 0.5f * len ),
                              across = Vector3Scale( Vector3{ -to.z, 0.0f, to.x }, 0.8f * g.m_size );
                const Vector3 m = Vector3Add( b, along );
                Color         col = g.m_color;
                col.a = static_cast<unsigned char>( static_cast<float>( col.a ) * 0.6f * wet );
                quad( Vector3Subtract( Vector3Subtract( m, along ), across ),
                      Vector3Add( Vector3Subtract( m, along ), across ), Vector3Add( Vector3Add( m, along ), across ),
                      Vector3Subtract( Vector3Add( m, along ), across ), col );
            }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    keepAlpha();

    // Rain, snow or blowing sand, and air streaks at speed; under the sea shafts of light, its snow and bubbles.
    const float rain = e.m_rain, snow = e.m_snow;
    if ( e.m_underwater > 0.3f )
    {
        // Shafts from the surface, a little slanted, brightest above, flickering with the waves.
        addKeepAlpha();
        setF( s, "intensity", 1.0f );
        setF( s, "roundSprite", 1.0f );
        rlBegin( RL_QUADS );
        const Vector3 slant = Vector3Normalize( Vector3{ 0.3f, -1.0f, 0.15f } );
        for ( size_t i = 0; i < m_shafts.size(); ++i )
        {
            const float   fi = static_cast<float>( i );
            const float   flicker = 0.55f + 0.45f * std::sin( in.m_time * ( 0.5f + 0.07f * fi ) + fi * 1.7f );
            const float   a = 60.0f * e.m_underwater * flicker;
            const Vector3 foot = m_shafts[i], top = Vector3Subtract( foot, Vector3Scale( slant, 40.0f ) );
            const Vector3 dir = Vector3Subtract( foot, top );
            Vector3       side = Vector3CrossProduct( dir, top );
            const float   len = Vector3Length( side );
            if ( len < 1e-6f ) continue;
            side = Vector3Scale( side, ( 2.0f + 1.3f * static_cast<float>( i % 4 ) ) / len );
            quad2( Vector3Add( top, side ), Vector3Subtract( top, side ), Vector3Subtract( foot, side ),
                   Vector3Add( foot, side ), Color{ 190, 236, 255, static_cast<unsigned char>( a ) },
                   Color{ 150, 220, 240, static_cast<unsigned char>( a * 0.35f ) } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
        keepAlpha();
        // Bubbles and the sea's snow, outside the tube only.
        setF( s, "intensity", 1.2f );
        rlBegin( RL_QUADS );
        const Vector3 across = Vector3Normalize( Vector3CrossProduct( fwd, Vector3{ 0, 1, 0 } ) );
        const int     n = static_cast<int>( static_cast<float>( m_drops.size() ) * 0.7f * e.m_underwater );
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 p = m_drops[static_cast<size_t>( i )];
            if ( std::abs( Vector3DotProduct( p, across ) ) < 8.5f && p.y < 7.0f ) continue;
            if ( i % 4 == 0 )
                billboard( p, 0.05f + 0.03f * static_cast<float>( i % 3 ), Color{ 215, 245, 255, 160 } );
            else
                billboard( p, 0.03f, Color{ 190, 214, 220, 100 } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    else if ( std::max( { e.m_leaves, e.m_petals, e.m_confetti } ) > std::max( 0.02f, std::max( rain, snow ) ) )
    {
        // Autumn leaves in their colours, blossom petals, or a festival's confetti.
        const bool leaves = e.m_leaves >= e.m_petals;
        Color      colors[4] = { leaves ? Color{ 214, 120, 40, 230 } : Color{ 250, 196, 214, 220 },
                                 leaves ? Color{ 190, 62, 40, 230 } : Color{ 250, 244, 240, 220 },
                                 leaves ? Color{ 226, 182, 60, 230 } : Color{ 244, 176, 200, 220 },
                                 leaves ? Color{ 150, 100, 52, 230 } : Color{ 252, 210, 224, 220 } };
        const bool confetti = e.m_confetti > std::max( e.m_leaves, e.m_petals ) && e.m_festival >= 0 &&
                              e.m_festival < static_cast<int>( festivals().size() );
        if ( confetti )
        {
            const auto &palette = festivals()[static_cast<size_t>( e.m_festival )].m_confetti;
            for ( size_t k = 0; k < 4 && !palette.empty(); ++k ) colors[k] = palette[k % palette.size()];
        }
        setF( s, "intensity", 1.2f );
        setF( s, "roundSprite", leaves ? 0.0f : 1.0f );
        rlBegin( RL_QUADS );
        const int n = static_cast<int>( static_cast<float>( m_drops.size() ) * 0.35f *
                                        std::max( { e.m_leaves, e.m_petals, e.m_confetti } ) );
        for ( int i = 0; i < n; ++i )
            billboard( m_drops[static_cast<size_t>( i )], leaves ? 0.07f : 0.05f, colors[i & 3] );
        rlEnd();
        rlDrawRenderBatchActive();
    }
    else if ( e.m_dust > std::max( 0.02f, std::max( rain, snow ) ) )
    {
        setF( s, "intensity", 1.1f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        const int     n = static_cast<int>( static_cast<float>( m_drops.size() ) * e.m_dust );
        const Vector3 blow = Vector3Subtract( Vector3{ 14.0f, 0.0f, 0.0f }, m_camVel );
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 p = m_drops[static_cast<size_t>( i )];
            ribbon( p, Vector3Subtract( p, Vector3Scale( blow, 0.035f ) ), 0.04f, Color{ 222, 178, 120, 120 } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    else if ( rain > 0.02f || snow > 0.02f )
    {
        const bool snowing = snow > rain;
        setF( s, "intensity", snowing ? 1.4f : 1.2f );
        setF( s, "roundSprite", snowing ? 1.0f : 0.0f );
        rlBegin( RL_QUADS );
        const int     n = static_cast<int>( static_cast<float>( m_drops.size() ) * ( snowing ? snow * 0.7f : rain ) );
        const Vector3 fall = snowing ? Vector3{ 0, -1.6f, 0 } : Vector3{ 0, -19.0f, 0 };
        const Vector3 rel = Vector3Subtract( fall, m_camVel );
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 p = m_drops[static_cast<size_t>( i )];
            if ( snowing )
                billboard( p, 0.07f, Color{ 245, 248, 255, 210 } );
            else
                ribbon( p, Vector3Subtract( p, Vector3Scale( rel, 0.03f ) ), 0.025f, Color{ 190, 200, 220, 110 } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    if ( e.m_drift > 0.02f && e.m_underwater <= 0.3f )
    {
        // Snow driven across the ground in thin streamers, ankle high: the track and what is on it stay in sight.
        setF( s, "intensity", 1.15f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        const int     n = static_cast<int>( static_cast<float>( m_drops.size() ) * 0.6f * e.m_drift );
        const Vector3 blow = Vector3Subtract( Vector3{ 19.0f, 0.0f, 0.0f }, m_camVel );
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 &d = m_drops[static_cast<size_t>( i )];
            if ( std::abs( d.x ) < 3.0f && std::abs( d.z ) < 4.0f ) continue;
            const Vector3  p{ d.x, -2.05f + 0.09f * static_cast<float>( i % 9 ), d.z };
            ribbon( p, Vector3Subtract( p, Vector3Scale( blow, 0.08f ) ), 0.03f + 0.012f * static_cast<float>( i % 4 ),
                    Color{ 214, 230, 255, 165 } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    if ( in.m_windStreaks > 0.01f )
    {
        setF( s, "intensity", 1.6f );
        setF( s, "roundSprite", 0.0f );
        rlBegin( RL_QUADS );
        const unsigned char a = static_cast<unsigned char>( 80.0f * std::min( 1.0f, in.m_windStreaks ) );
        for ( const Vector3 &p : m_streaks )
        {
            if ( std::abs( p.x ) < 2.0f && std::abs( p.z ) < 2.0f ) continue;
            ribbon( p, Vector3Subtract( p, Vector3Scale( m_camVel, 0.05f ) ), 0.03f, Color{ 230, 240, 255, a } );
        }
        rlEnd();
        rlDrawRenderBatchActive();
    }
    rlSetTexture( 0 );
    EndBlendMode();
    EndShaderMode();
    rlEnableDepthMask();
}

void Renderer::post( const SceneInput &in )
{
    const Environment &e = in.m_env;
    const int          bw = m_bloomA.texture.width, bh = m_bloomA.texture.height;
    const int          cw = m_bloomC.texture.width, ch = m_bloomC.texture.height;

    // The reflections: what stands above the wet road and the puddles, mirrored below its foot.
    BeginTextureMode( m_mirrored );
    BeginShaderMode( m_mirror.m_shader );
    setF( m_mirror.m_shader, "time", std::fmod( in.m_time, 100.0f ) );
    setF( m_mirror.m_shader, "aspect", static_cast<float>( m_targetW ) / static_cast<float>( m_targetH ) );
    blit( m_scene.texture, m_targetW, m_targetH );
    EndShaderMode();
    EndTextureMode();
    m_gpu.mark( GpuTimer::MIRROR );
    const Texture2D &scene = m_mirrored.texture;

    BeginTextureMode( m_bloomA );
    BeginShaderMode( m_bright.m_shader );
    setV2( m_bright.m_shader, "texel", 1.0f / static_cast<float>( m_targetW ) * 2.0f,
           1.0f / static_cast<float>( m_targetH ) * 2.0f );
    setF( m_bright.m_shader, "threshold", 1.0f );
    blit( scene, bw, bh );
    EndShaderMode();
    EndTextureMode();

    auto blurPass = [&]( RenderTexture2D &src, RenderTexture2D &dst, float dx, float dy )
    {
        BeginTextureMode( dst );
        BeginShaderMode( m_blur.m_shader );
        setV2( m_blur.m_shader, "dir", dx / static_cast<float>( src.texture.width ),
               dy / static_cast<float>( src.texture.height ) );
        blit( src.texture, dst.texture.width, dst.texture.height );
        EndShaderMode();
        EndTextureMode();
    };
    for ( float k : { 1.0f, 2.0f } )
    {
        blurPass( m_bloomA, m_bloomB, k, 0.0f );
        blurPass( m_bloomB, m_bloomA, 0.0f, k );
    }
    BeginTextureMode( m_bloomC );
    blit( m_bloomA.texture, cw, ch );
    EndTextureMode();
    for ( float k : { 1.0f, 2.0f } )
    {
        blurPass( m_bloomC, m_bloomD, k, 0.0f );
        blurPass( m_bloomD, m_bloomC, 0.0f, k );
    }

    m_gpu.mark( GpuTimer::BLOOM );
    const Shader &c = m_composite.m_shader;
    BeginTextureMode( m_ldr );
    BeginShaderMode( c );
    SetShaderValueTexture( c, uniformAt( c, "bloom1" ), m_bloomA.texture );
    SetShaderValueTexture( c, uniformAt( c, "bloom2" ), m_bloomC.texture );
    setF( c, "bloomStrength", e.m_bloom * 0.45f );
    setF( c, "exposure", e.m_exposure );
    setF( c, "saturation", e.m_saturation );
    airPostUniforms( c, e );
    setF( c, "vignette", 0.32f );
    setF( c, "blurAmount", in.m_speedBlur );
    setF( c, "aberration", in.m_aberration );
    setV2( c, "blurCenter", 0.5f, 0.52f );
    setV2( c, "sunUv", m_sunUv.x, m_sunUv.y );
    setF( c, "flare", m_flare );
    setF( c, "aspect", static_cast<float>( m_targetW ) / static_cast<float>( m_targetH ) );
    setF( c, "lensRain", in.m_lensRain );
    setF( c, "heat", e.m_heat );
    setV2( c, "depthRange", NearPlane, FarPlane );
    if ( e.m_heat > 0.0f )
    {
        Texture2D depthTexture = m_scene.depth;   // the scene's distances, for the haze over the far land only
        SetShaderValueTexture( c, uniformAt( c, "sceneDepth" ), depthTexture );
    }
    setF( c, "speed", clampf( m_camVel.x * m_camVel.x + m_camVel.z * m_camVel.z, 0.0f, 6400.0f ) / 6400.0f );
    setF( c, "time", std::fmod( in.m_time, 100.0f ) );
    blit( scene, m_targetW, m_targetH );
    EndShaderMode();
    EndTextureMode();

    BeginShaderMode( m_fxaa.m_shader );
    setV2( m_fxaa.m_shader, "texel", 1.0f / static_cast<float>( m_targetW ), 1.0f / static_cast<float>( m_targetH ) );
    DrawTexturePro( m_ldr.texture,
                    Rectangle{ 0, 0, static_cast<float>( m_ldr.texture.width ), -static_cast<float>( m_ldr.texture.height ) },
                    Rectangle{ m_screenAt.x, m_screenAt.y, static_cast<float>( m_screenW ), static_cast<float>( m_screenH ) },
                    Vector2{ 0, 0 }, 0.0f, WHITE );
    EndShaderMode();
    m_gpu.mark( GpuTimer::POST );
}

}   // namespace sunstreak
