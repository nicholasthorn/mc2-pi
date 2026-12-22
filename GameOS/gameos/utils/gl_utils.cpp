#ifdef PLATFORM_WINDOWS
#include <windows.h>
#endif
#include <cassert>
#include <initializer_list>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#include "Gates/gate.h"
#include "render_options.h"
#include "utils/graphics.h"
#include "utils/mc2log.h"
#include "utils/pixel_repack.h"
#include "utils/shader_builder.h"
#include "utils/gl_utils.h"
#include "utils/vec.h"
#include "utils/camera.h"
#include "utils/gl_render_constants.h"
#include "utils/Image.h"

uint32_t vec4_to_uint32(const vec4& v) {

    uint32_t x = (uint32_t)(clamp(v.x, 0.0f, 1.0f) * 255.0f);
    uint32_t y = (uint32_t)(clamp(v.y, 0.0f, 1.0f) * 255.0f);
    uint32_t z = (uint32_t)(clamp(v.z, 0.0f, 1.0f) * 255.0f);
    uint32_t w = (uint32_t)(clamp(v.w, 0.0f, 1.0f) * 255.0f);

    uint32_t res = x | (y<<8) | (z<<16) | (w<<24);
    return res;
}

vec4 uint32_to_vec4(uint32_t v) {

	float x = v & 0xff;
	float y = (v>>8) & 0xff;
	float z = (v>>16) & 0xff;
	float w = (v>>24) & 0xff;

	return (1.0f / 255.0f) * vec4(x, y, z, w);
}

// maybe just 
// header: extern uint32_t TF_R8
// cpp: TF_R8 = GL_R8 
// ?
//
const GLint textureFormats[TF_COUNT] = {
    0,
    GL_RED,
    GL_RG,
    GL_RGB,
    GL_RGBA,

    GL_RED, // was GL_R, which is a texgen coordinate, not a pixel format
    GL_RG,
    GL_RGB,
    GL_RGBA,
};

const GLint textureInternalFormats[TF_COUNT] = {
    0,
    GL_R8,
    GL_RG8,
    GL_RGB8,
    GL_RGBA8,

    GL_R32F,
    GL_RG32F,
    GL_RGB32F,
    GL_RGBA32F,
};


const int textureFormatNumChannels[TF_COUNT] = {
    0,
    1,
    2,
    3,
    4,
    1,
    2,
    3,
    4
};

const GLint textureFormatChannelType[TF_COUNT] = {
    0,
    GL_UNSIGNED_BYTE,
    GL_UNSIGNED_BYTE,
    GL_UNSIGNED_BYTE,
    GL_UNSIGNED_BYTE,
    GL_FLOAT,
    GL_FLOAT,
    GL_FLOAT,
    GL_FLOAT,
};

const static uint32_t textureFormatChannelSize[TF_COUNT] = {
    0,
    1,
    1,
    1,
    1,
    4,
    4,
    4,
    4,
};

uint32_t
getTexFormatPixelSize(TexFormat fmt) {

    assert(sizeof(textureFormatChannelSize)/sizeof(textureFormatChannelSize[0]) == TF_COUNT);
    assert(sizeof(textureFormatNumChannels)/sizeof(textureFormatNumChannels[0]) == TF_COUNT);

    return textureFormatChannelSize[fmt] * textureFormatNumChannels[fmt];
}

const GLuint textureType[TT_COUNT] = {
    0,
    GL_TEXTURE_1D,
    GL_TEXTURE_1D_ARRAY,
    GL_TEXTURE_2D,
    GL_TEXTURE_2D_ARRAY,
    GL_TEXTURE_2D_MULTISAMPLE,
    GL_TEXTURE_2D_MULTISAMPLE_ARRAY,
    GL_TEXTURE_3D,
    GL_TEXTURE_CUBE_MAP,
    GL_TEXTURE_CUBE_MAP_ARRAY,
};

GLuint getTexType(TexType tt) {
    assert(tt > TT_NONE && tt < TT_COUNT);
    return textureType[tt];
}

const GLint textureAddressMode[TAM_COUNT] = {
    0,
    GL_CLAMP_TO_EDGE,
    GL_REPEAT
};

GLint getTextureAddressMode(TexAddressMode address_mode) {
    assert(address_mode > TAM_NONE && address_mode < TAM_COUNT);
    return textureAddressMode[address_mode];
}

const GLint textureFilterMode[TFM_COUNT] = {
    0,
    GL_NEAREST,
    GL_LINEAR,
    GL_NEAREST_MIPMAP_NEAREST,
    GL_NEAREST_MIPMAP_LINEAR,
    GL_LINEAR_MIPMAP_NEAREST,
    GL_LINEAR_MIPMAP_LINEAR,
};

GLint getTextureFilterMode(TexFilterMode filter_mode) {
    assert(filter_mode > TFM_NONE && filter_mode < TFM_COUNT);
    return textureFilterMode[filter_mode];
}

static bool s_generate_mipmaps = false;

void setGenerateMipmaps(bool on)
{
    s_generate_mipmaps = on;
}

// formats ES 3 can generate mipmaps for (colour-renderable and filterable)
static bool canMipmap(TexFormat fmt)
{
    return fmt == TF_R8 || fmt == TF_RGB8 || fmt == TF_RGBA8;
}

// a texture just created from data (bound): mipmaps if they are on and its
// format can. Dynamic textures, rewritten every frame, get none: their mips
// would be regenerated on each upload.
static void addMipmaps(Texture& t)
{
    if(s_generate_mipmaps && canMipmap(t.fmt_)) {
        glGenerateMipmap(GL_TEXTURE_2D);
        t.mipmapped = true;
    }
}

void destroyTexture(Texture* tex)
{
    assert(tex);

    if(tex->isValid())
        glDeleteTextures(1, &tex->id);
}


Texture create2DTexture(int w, int h, TexFormat fmt, const uint8_t* texdata)
{
	GLuint texID;
	glGenTextures(1, &texID);
	glBindTexture(GL_TEXTURE_2D, texID);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, textureInternalFormats[fmt], 
            w, h, 0, textureFormats[fmt], textureFormatChannelType[fmt], texdata);
    CHECK_GL_ERROR

	//glGenerateMipmap(GL_TEXTURE_2D);

	Texture t;
	t.id = texID;
	t.w = w;
	t.h = h;
	t.fmt_ = fmt;
    t.type_ = TT_2D;
    t.format = (GLenum)-1;
    addMipmaps(t);

	return t;
}

// The context's version as major * 10 + minor (46 for 4.6, 31 for ES 3.1)
static int glVersion()
{
    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    return major * 10 + minor;
}

// Whether the driver lists any of these extensions
static bool glHasExtension(std::initializer_list<const char*> names)
{
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for(GLint i = 0; i < count; ++i) {
        const char* name = (const char*)glGetStringi(GL_EXTENSIONS, i);
        if(!name)
            continue;
        for(const char* wanted : names)
            if(!strcmp(name, wanted))
                return true;
    }
    return false;
}

const ktx2::DriverFormats& ktx2DriverFormats()
{
    static const ktx2::DriverFormats found = [] {
        ktx2::DriverFormats f;
#ifdef MC2_GLES
        f.etc2 = true;      // part of ES 3.0
#else
        f.bptc = glVersion() >= 42;
        f.etc2 = glVersion() >= 43;
#endif
        f.s3tc = glHasExtension({"GL_EXT_texture_compression_s3tc"});
        f.bptc = f.bptc || glHasExtension({"GL_ARB_texture_compression_bptc", "GL_EXT_texture_compression_bptc"});
        f.etc2 = f.etc2 || glHasExtension({"GL_ARB_ES3_compatibility"});
        f.astc = glHasExtension({"GL_KHR_texture_compression_astc_ldr"});
        CHECK_GL_ERROR
        MC2_LOG_OUT(Gl, Info, "[KTX2] the driver takes{}{}{}{}", f.s3tc ? " BC1-BC3" : "", f.bptc ? " BC7" : "",
               f.etc2 ? " ETC2" : "", f.astc ? " ASTC" : "");
        if(mc2::gate::get<"MC2_KTX2_DECODE">()) {
            MC2_LOG_OUT(Gl, Info, "[KTX2] MC2_KTX2_DECODE: BC files are decoded all the same");
            f.s3tc = f.bptc = false;
        }
        return f;
    }();
    return found;
}

// GL's name for the format if the driver takes it, else 0. Numbers from GL's
// extensions: not every GL header has them all.
static GLenum compressedInternalFormat(const ktx2::Format& format)
{
    const ktx2::DriverFormats& has = ktx2DriverFormats();
    switch(format.codec) {
        case ktx2::Codec::Bc1Rgb:     return has.s3tc ? 0x83F0 : 0;     // COMPRESSED_RGB_S3TC_DXT1_EXT
        case ktx2::Codec::Bc1Rgba:    return has.s3tc ? 0x83F1 : 0;     // COMPRESSED_RGBA_S3TC_DXT1_EXT
        case ktx2::Codec::Bc3:        return has.s3tc ? 0x83F3 : 0;     // COMPRESSED_RGBA_S3TC_DXT5_EXT
        case ktx2::Codec::Bc7:        return has.bptc ? 0x8E8C : 0;     // COMPRESSED_RGBA_BPTC_UNORM
        case ktx2::Codec::Etc2Rgb8:   return has.etc2 ? 0x9274 : 0;     // COMPRESSED_RGB8_ETC2
        case ktx2::Codec::Etc2Rgb8A1: return has.etc2 ? 0x9276 : 0;     // COMPRESSED_RGB8_PUNCHTHROUGH_ALPHA1_ETC2
        case ktx2::Codec::Etc2Rgba8:  return has.etc2 ? 0x9278 : 0;     // COMPRESSED_RGBA8_ETC2_EAC
        case ktx2::Codec::Astc:       return has.astc ? 0x93B0 + format.astcSize : 0;   // COMPRESSED_RGBA_ASTC_4x4_KHR and on
        case ktx2::Codec::Rgba8:
        case ktx2::Codec::Etc1s:        // transcoded first
        case ktx2::Codec::Uastc:      break;
    }
    return 0;
}

ktx2::Target ktx2BasisTarget()
{
    static const ktx2::Target target = [] {
        const ktx2::DriverFormats& has = ktx2DriverFormats();
#ifdef MC2_GLES
        constexpr bool gles = true;
#else
        constexpr bool gles = false;
#endif
        ktx2::Target t = ktx2::basisTarget(has, gles);
        namespace gate = mc2::gate;
        std::optional<ktx2::Target> wanted;
        if(gate::is<"MC2_BASIS_TARGET", "bc7">())        wanted = ktx2::Target::Bc7;
        else if(gate::is<"MC2_BASIS_TARGET", "bc">())    wanted = ktx2::Target::Bc;
        else if(gate::is<"MC2_BASIS_TARGET", "astc">())  wanted = ktx2::Target::Astc4x4;
        else if(gate::is<"MC2_BASIS_TARGET", "etc2">())  wanted = ktx2::Target::Etc2;
        else if(gate::is<"MC2_BASIS_TARGET", "rgba8">()) wanted = ktx2::Target::Rgba8;
        if(wanted && ktx2::targetSupported(has, *wanted))
            t = *wanted;
        else if(wanted)
            MC2_LOG_OUT(Gl, Warn, "[KTX2] MC2_BASIS_TARGET: the driver does not take {}", ktx2::targetName(*wanted));
        MC2_LOG_OUT(Gl, Info, "[KTX2] Basis Universal files are transcoded to {}", ktx2::targetName(t));
        return t;
    }();
    return target;
}

bool ktx2FormatSupported(const ktx2::Format& format)
{
    return format.codec == ktx2::Codec::Rgba8 || compressedInternalFormat(format) != 0;
}

std::span<const uint8_t> ktx2Pixels(const ktx2::Format& format, const ktx2::Level& level, std::vector<uint8_t>& scratch)
{
    if(format.codec == ktx2::Codec::Rgba8)
        return level.data;
    auto rgba = ktx2::decode(format, level);
    if(!rgba)
        return {};
    scratch = std::move(*rgba);
    return scratch;
}

Texture createKtx2Texture(const ktx2::Texture& file, bool opaque, std::span<const uint8_t> basePixels)
{
    if(file.format.isBasis()) {
        MC2_LOG_OUT(Gl, Error, "[KTX2] a Basis Universal texture must be transcoded before it is uploaded");
        return Texture();
    }
    const GLenum glFormat = compressedInternalFormat(file.format);
    const bool compressed = glFormat != 0;
    const ktx2::Level& base = file.levels[0];
    std::vector<uint8_t> scratch;
    Texture t;
    if(!compressed) {
        if(basePixels.empty())
            basePixels = ktx2Pixels(file.format, base, scratch);
        if(basePixels.empty())
            return t;
        t = create2DTexture(base.width, base.height, TF_RGBA8, basePixels.data());
    } else {
        glGenTextures(1, &t.id);
        glBindTexture(GL_TEXTURE_2D, t.id);
        t.w = base.width;
        t.h = base.height;
        t.fmt_ = TF_RGBA8;      // what its pixels are to the shaders
        t.type_ = TT_2D;
        t.format = (GLenum)-1;
        t.compressed = true;
        glCompressedTexImage2D(GL_TEXTURE_2D, 0, glFormat, base.width, base.height, 0,
                               (GLsizei)base.data.size(), base.data.data());
    }
    for(size_t i = 1; i < file.levels.size(); ++i) {
        const ktx2::Level& level = file.levels[i];
        if(compressed) {
            glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)i, glFormat, level.width,
                                   level.height, 0, (GLsizei)level.data.size(), level.data.data());
        } else {
            glTexImage2D(GL_TEXTURE_2D, (GLint)i, GL_RGBA8, level.width, level.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         ktx2Pixels(file.format, level, scratch).data());
        }
    }
    if(file.levels.size() > 1 || compressed) {
        // a file may hold part of a chain: no level past it is sampled
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)file.levels.size() - 1);
        t.mipmapped = file.levels.size() > 1;
    }
    if(opaque)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);
    CHECK_GL_ERROR
    return t;
}

Texture createDynamicTexture(int w, int h, TexFormat fmt)
{
	GLuint texID;
	glGenTextures(1, &texID);
	glBindTexture(GL_TEXTURE_2D, texID);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, textureInternalFormats[fmt], 
            w, h, 0, textureFormats[fmt], textureFormatChannelType[fmt], NULL);
    CHECK_GL_ERROR

	Texture t;
	t.id = texID;
	t.w = w;
	t.h = h;
	t.fmt_ = fmt;
    t.type_ = TT_2D;
    t.format = (GLenum)-1;

	return t;
}

Texture create3DTextureF(int w, int h, int depth)
{
	GLuint texID;
	glGenTextures(1, &texID);
	glBindTexture(GL_TEXTURE_3D, texID);

	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_R32F, w, h, depth, 0, GL_RED, GL_FLOAT, NULL);

	Texture t;
	t.id = texID;
	t.w = w;
	t.h = h;
	t.depth = depth;
	t.format = GL_RED;
    t.type_ = TT_3D;
    t.fmt_ = TF_R32F;

	return t;
}

Texture createPBO(int w, int h, GLenum fmt, int el_size)
{
	GLuint pbo;
	glGenBuffers(1, &pbo);
	glBindBuffer(GL_ARRAY_BUFFER, pbo);
	glBufferData(GL_ARRAY_BUFFER,	w*h*4*el_size,	NULL, GL_STATIC_DRAW);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	Texture t;
	t.id = pbo;
	t.w = w;
	t.h = h;
	t.format = fmt;

	return t;
}

bool updateTextureRect(const Texture& t, int x, int y, int w, int h, const void* rgba) {
    if(t.fmt_ != TF_RGBA8 || t.compressed || x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > static_cast<int>(t.w) || y + h > static_cast<int>(t.h))
        return false;
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    CHECK_GL_ERROR
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if(t.mipmapped)
        glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void updateTexture(const Texture& t, void* pdata, TexFormat pdata_format/*= TF_COUNT*/) {

	glBindTexture(GL_TEXTURE_2D, t.id);
    assert(t.fmt_ != TF_NONE && "t.format is deprecated");
    if(t.fmt_ != TF_NONE) {
        // TODO: keep this all in platform dependent data of texture
        //GLint int_fmt = textureInternalFormats[t.fmt_];
        GLenum fmt = (pdata_format == TF_COUNT) ? textureFormats[t.fmt_] : textureFormats[pdata_format];
        GLenum ch_type = textureFormatChannelType[t.fmt_];
	    //glTexImage2D(GL_TEXTURE_2D, 0, int_fmt, t.w, t.h, 0, fmt, ch_type, pdata);
        
	    //glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pdata);
#ifdef MC2_GLES
        // ES won't convert between channel counts on upload (desktop GL does),
        // e.g. RGBA8 data from Lock()/Unlock() into an RGB8 texture: repack.
        std::vector<uint8_t> repacked;
        if(pdata_format != TF_COUNT && pdata_format != t.fmt_ &&
           pdata_format <= TF_RGBA8 && t.fmt_ <= TF_RGBA8) {
            const int dst_n = textureFormatNumChannels[t.fmt_];
            repacked.resize((size_t)t.w * t.h * dst_n);
            repackPixels8((const uint8_t*)pdata, textureFormatNumChannels[pdata_format],
                          repacked.data(), dst_n, (size_t)t.w * t.h);
            pdata = repacked.data();
            fmt = textureFormats[t.fmt_];
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        }
#endif
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, t.w, t.h, fmt, ch_type, pdata);
		CHECK_GL_ERROR
#ifdef MC2_GLES
        if(!repacked.empty())
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
#endif
		if(t.mipmapped)
		    glGenerateMipmap(GL_TEXTURE_2D);
    } else {
        // deprecated
	    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, t.format, GL_UNSIGNED_BYTE, pdata);
        CHECK_GL_ERROR
    }
	glBindTexture(GL_TEXTURE_2D, 0);
}

void setSamplerParams(TexType tt, TexAddressMode address_mode, TexFilterMode filter) {

    GLuint tex_type = getTexType(tt);

    GLint tam = getTextureAddressMode(address_mode);
    GLint tfm = getTextureFilterMode(filter);

	glTexParameteri(tex_type, GL_TEXTURE_WRAP_S, tam);
	glTexParameteri(tex_type, GL_TEXTURE_WRAP_T, tam);
	glTexParameteri(tex_type, GL_TEXTURE_WRAP_R, tam);

	glTexParameteri(tex_type, GL_TEXTURE_MAG_FILTER, tfm);
	glTexParameteri(tex_type, GL_TEXTURE_MIN_FILTER, tfm);

}

// the same enums in GL 4.6 core, ARB_ and EXT_texture_filter_anisotropic
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

float maxTextureAnisotropy()
{
    static const float max_aniso = []() {
#ifdef MC2_GLES
        bool has = false;
#else
        bool has = glVersion() >= 46;
#endif
        has = has || glHasExtension({"GL_EXT_texture_filter_anisotropic", "GL_ARB_texture_filter_anisotropic"});
        GLfloat value = 1.0f;
        if(has)
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &value);
        CHECK_GL_ERROR
        const auto str = [](GLenum name) {
            const char* s = reinterpret_cast<const char*>(glGetString(name));
            return std::string_view(s ? s : "");
        };
        if(has && mc2::render_options::anisotropyUnlimited(str(GL_RENDERER), str(GL_VERSION))) {
            MC2_LOG_OUT(Gl, Info, "[GL] anisotropic filtering: off, llvmpipe before Mesa 24.3 does not limit it");
            return 1.0f;
        }
        MC2_LOG_OUT(Gl, Info, "[GL] anisotropic filtering: {}", has ? "up to " + std::to_string(value) + "x" : std::string("none"));
        return has ? value : 1.0f;
    }();
    return max_aniso;
}

void setSamplerParams(const Texture& t, TexAddressMode address_mode, TexFilterMode filter, float anisotropy,
                      bool useMips) {

    setSamplerParams(t.type_, address_mode, filter);
    if(t.mipmapped && useMips && filter == TFM_LINEAR) {
        GLuint tex_type = getTexType(t.type_);
        glTexParameteri(tex_type, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        // the ground and units are seen at grazing angles, the more so on a
        // tabletop; 1 is off. Not set without the extension: it is an error.
        if(maxTextureAnisotropy() > 1.0f)
            glTexParameterf(tex_type, GL_TEXTURE_MAX_ANISOTROPY_EXT, anisotropy);
    }
}

void getTextureData(const Texture& t, int lod, unsigned char* poutdata, TexFormat format/*= TF_COUNT*/) {

    glBindTexture(GL_TEXTURE_2D, t.id);
    GLenum fmt = (format == TF_COUNT) ? textureFormats[t.fmt_] : textureFormats[format];
    GLenum ch_type = textureFormatChannelType[t.fmt_];
#ifdef MC2_GLES
    // no glGetTexImage in ES: attach the level to a scratch FBO and read it back
    glBindTexture(GL_TEXTURE_2D, 0);
    GLint prev_fbo = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prev_fbo);
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.id, lod);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, t.w >> lod, t.h >> lod, fmt, ch_type, poutdata);
    CHECK_GL_ERROR
    glBindFramebuffer(GL_READ_FRAMEBUFFER, prev_fbo);
    glDeleteFramebuffers(1, &fbo);
#else
    glGetTexImage(GL_TEXTURE_2D, lod, fmt, ch_type, poutdata);
    CHECK_GL_ERROR
    glBindTexture(GL_TEXTURE_2D, 0);
#endif
}

#ifndef MC2_GLES // immediate-mode debug helpers, desktop compatibility profile only
void draw_quad(float x0, float y0, float x1, float y1)
{
	glBegin(GL_QUADS);
	
	glTexCoord2f(0,0);
	glVertex2f(x0,y0);
		
	glTexCoord2f(1,0);
	glVertex2f(x1, y0);
		
	glTexCoord2f(1,1);
	glVertex2f(x1, y1);
		
	glTexCoord2f(0,1);
	glVertex2f(x0, y1);

	glEnd();
}
#endif // MC2_GLES


void applyTexture(glsl_program* program, int unit, const char* name, GLuint texid)
{
    assert(program->samplers_.count( name ));

	if(program->samplers_.count( name ))
	{
		glActiveTexture(GL_TEXTURE0 + unit);
		glBindTexture(GL_TEXTURE_2D, texid);
		program->samplers_[ name ]->setUnit(unit);
        CHECK_GL_ERROR
	}
}

void applyPBO(glsl_program* program, int unit, const char* name, const Texture pbo, const Texture tex)
{
	if(program->samplers_.count( name ))
	{
		assert(pbo.h==tex.h && pbo.w==tex.w && pbo.format==tex.format);
		glActiveTexture(GL_TEXTURE0 + unit);
		glBindTexture(GL_TEXTURE_2D, tex.id);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo.id);
		glTexImage2D(GL_TEXTURE_2D, 0, pbo.format, pbo.w, pbo.h, 0, pbo.format, GL_UNSIGNED_BYTE, 0);
		program->samplers_[ name ]->setUnit(unit);
	}
}

#ifndef MC2_GLES
void draw_in_2d(int w, int h, render_func_t prenderfunc, void* puserdata)
{
	glViewport(0, 0, w, h);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
    mat4 ortho_proj = orthoMatrix(0, (float)w, (float)h, 0, -1.0f, 1.0f, false);
	//gluOrtho2D(0, w, 0, h);
    glLoadTransposeMatrixf((const float*)ortho_proj);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	prenderfunc(w, h, puserdata);

	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}
#endif // MC2_GLES


GLuint makeBuffer(GLenum target, const GLvoid* buffer_data, GLsizei buffer_size, GLenum type)
{
	GLuint buffer;
	glGenBuffers(1, &buffer);
    CHECK_GL_ERROR
	glBindBuffer(target, buffer);
    CHECK_GL_ERROR
	glBufferData(target, buffer_size, buffer_data, type);
    CHECK_GL_ERROR
	glBindBuffer(target, 0);
    CHECK_GL_ERROR
	return buffer;
}

void updateBuffer(GLuint buf, GLenum target, const GLvoid* buffer_data, GLsizei buffer_size)
{
	assert(buf && buffer_data);
	glBindBuffer(target, buf);
    CHECK_GL_ERROR
	glBufferSubData(target, 0, buffer_size, buffer_data);
    CHECK_GL_ERROR
	glBindBuffer(target, 0);
    CHECK_GL_ERROR
}


void updateBuffer(GLuint buf, GLenum target, const GLvoid* buffer_data, GLsizei buffer_size, GLenum type)
{
	assert(buf && buffer_data);
	glBindBuffer(target, buf);
    CHECK_GL_ERROR
	glBufferData(target, buffer_size, buffer_data, type);
    CHECK_GL_ERROR
	glBindBuffer(target, 0);
    CHECK_GL_ERROR
}



///////////////////////////////////////////////////////////////////////////////
// draw a textured cube with GL_TRIANGLES
///////////////////////////////////////////////////////////////////////////////
#ifndef MC2_GLES
void draw_textured_cube(GLuint textureId)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, textureId);

	glColor4f(1, 1, 1, 1);
	glBegin(GL_TRIANGLES);
	// front faces
	glNormal3f(0,0,1);
	// face v0-v1-v2
	glTexCoord2f(1,1);  glVertex3f(1,1,1);
	glTexCoord2f(0,1);  glVertex3f(-1,1,1);
	glTexCoord2f(0,0);  glVertex3f(-1,-1,1);
	// face v2-v3-v0
	glTexCoord2f(0,0);  glVertex3f(-1,-1,1);
	glTexCoord2f(1,0);  glVertex3f(1,-1,1);
	glTexCoord2f(1,1);  glVertex3f(1,1,1);

	// right faces
	glNormal3f(1,0,0);
	// face v0-v3-v4
	glTexCoord2f(0,1);  glVertex3f(1,1,1);
	glTexCoord2f(0,0);  glVertex3f(1,-1,1);
	glTexCoord2f(1,0);  glVertex3f(1,-1,-1);
	// face v4-v5-v0
	glTexCoord2f(1,0);  glVertex3f(1,-1,-1);
	glTexCoord2f(1,1);  glVertex3f(1,1,-1);
	glTexCoord2f(0,1);  glVertex3f(1,1,1);

	// top faces
	glNormal3f(0,1,0);
	// face v0-v5-v6
	glTexCoord2f(1,0);  glVertex3f(1,1,1);
	glTexCoord2f(1,1);  glVertex3f(1,1,-1);
	glTexCoord2f(0,1);  glVertex3f(-1,1,-1);
	// face v6-v1-v0
	glTexCoord2f(0,1);  glVertex3f(-1,1,-1);
	glTexCoord2f(0,0);  glVertex3f(-1,1,1);
	glTexCoord2f(1,0);  glVertex3f(1,1,1);

	// left faces
	glNormal3f(-1,0,0);
	// face  v1-v6-v7
	glTexCoord2f(1,1);  glVertex3f(-1,1,1);
	glTexCoord2f(0,1);  glVertex3f(-1,1,-1);
	glTexCoord2f(0,0);  glVertex3f(-1,-1,-1);
	// face v7-v2-v1
	glTexCoord2f(0,0);  glVertex3f(-1,-1,-1);
	glTexCoord2f(1,0);  glVertex3f(-1,-1,1);
	glTexCoord2f(1,1);  glVertex3f(-1,1,1);

	// bottom faces
	glNormal3f(0,-1,0);
	// face v7-v4-v3
	glTexCoord2f(0,0);  glVertex3f(-1,-1,-1);
	glTexCoord2f(1,0);  glVertex3f(1,-1,-1);
	glTexCoord2f(1,1);  glVertex3f(1,-1,1);
	// face v3-v2-v7
	glTexCoord2f(1,1);  glVertex3f(1,-1,1);
	glTexCoord2f(0,1);  glVertex3f(-1,-1,1);
	glTexCoord2f(0,0);  glVertex3f(-1,-1,-1);

	// back faces
	glNormal3f(0,0,-1);
	// face v4-v7-v6
	glTexCoord2f(0,0);  glVertex3f(1,-1,-1);
	glTexCoord2f(1,0);  glVertex3f(-1,-1,-1);
	glTexCoord2f(1,1);  glVertex3f(-1,1,-1);
	// face v6-v5-v4
	glTexCoord2f(1,1);  glVertex3f(-1,1,-1);
	glTexCoord2f(0,1);  glVertex3f(1,1,-1);
	glTexCoord2f(0,0);  glVertex3f(1,-1,-1);
	glEnd();

	if(textureId)
		glBindTexture(GL_TEXTURE_2D, 0);
}
#endif // MC2_GLES


Texture load_texture_from_file(const char* texName)
{
	Texture t;

	Image* fontTexture_ = new Image();
	if( false == fontTexture_->loadFromFile(texName) )
		return t;
	
	// support only 32bit textures :P

	int bpp = getBytesPerPixel(fontTexture_->getFormat());
	assert(bpp == 3 || bpp == 4);
	GLenum format = bpp==3 ? GL_RGB : GL_RGBA;

	glGenTextures(1, &t.id);
	glBindTexture(GL_TEXTURE_2D, t.id);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, format, fontTexture_->getWidth(), 
		fontTexture_->getHeight(), 0, format, GL_UNSIGNED_BYTE, 
		fontTexture_->getPixels());


	t.w = fontTexture_->getWidth();
	t.h = fontTexture_->getHeight();
	t.format = format;
	t.depth = 1;

	glBindTexture(GL_TEXTURE_2D, 0);
	
	delete fontTexture_;

	return t;
}

/*
glMesh<SIMPLE_VERTEX_PTN>* make_mesh_from_file(const char* filepath)
{
	assert(filepath);
	COMMON_MESH* pcomesh = load_mesh_from_binary(filepath);
	assert(pcomesh);

	if(pcomesh->va.stride != sizeof(SIMPLE_VERTEX_PTN))
		return 0;
	if(pcomesh->vd.decl.size() !=3)
		return 0;
	if(pcomesh->vd.decl[0].comp_type!=TYPE_FLOAT || pcomesh->vd.decl[0].num_comp!=3)
		return 0;
	if(pcomesh->vd.decl[1].comp_type!=TYPE_FLOAT || pcomesh->vd.decl[1].num_comp!=2)
		return 0;
	if(pcomesh->vd.decl[2].comp_type!=TYPE_FLOAT || pcomesh->vd.decl[2].num_comp!=3)
		return 0;
	
	glMesh<SIMPLE_VERTEX_PTN>* pmesh = new glMesh<SIMPLE_VERTEX_PTN>();
	pmesh->num_indices_ = 0;
	pmesh->num_vertices_ = pcomesh->va.num_vertices;
	pmesh->prim_type_ = GL_TRIANGLES;
	pmesh->pvertices_ = new SIMPLE_VERTEX_PTN[pcomesh->va.num_vertices];
	memcpy(pmesh->pvertices_, pcomesh->va.data, pcomesh->va.num_vertices*sizeof(SIMPLE_VERTEX_PTN));

	delete pcomesh;

	pmesh->gen_hw(GL_STATIC_DRAW);
	return pmesh;
}
*/
