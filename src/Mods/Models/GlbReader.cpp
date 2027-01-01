#include "GlbReader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Json/Json.h"
#include "Utility/Exception.h"
#include "Utility/String/Format.h"

namespace {

constexpr uint32_t GLB_MAGIC = 0x46546C67; // "glTF".
constexpr int GLB_VERSION = 2;
constexpr uint32_t GLB_CHUNK_JSON = 0x4E4F534A; // "JSON".
constexpr uint32_t GLB_CHUNK_BIN = 0x004E4942; // "BIN\0".

constexpr int COMPONENT_UNSIGNED_SHORT = 5123;
constexpr int COMPONENT_UNSIGNED_INT = 5125;
constexpr int COMPONENT_FLOAT = 5126;

constexpr int PRIMITIVE_MODE_TRIANGLES = 4;

constexpr int TEXTURE_WRAP_REPEAT = 10497;

constexpr size_t PNG_SIGNATURE_SIZE = 8;
constexpr uint8_t PNG_SIGNATURE[PNG_SIGNATURE_SIZE] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

uint16_t readU16(const uint8_t *data) {
    return static_cast<uint16_t>(data[0]) | (static_cast<uint16_t>(data[1]) << 8);
}

uint32_t readU32(const uint8_t *data) {
    return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

float readFloat32(const uint8_t *data) {
    uint32_t bits = readU32(data);
    float result = 0.0f;
    static_assert(sizeof(result) == sizeof(bits));
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

const Json &requireMember(const Json &object, std::string_view key, std::string_view context) {
    if (!object.is_object())
        throw Exception("{} must be a JSON object", context);
    if (!object.contains(std::string(key)))
        throw Exception("{} is missing field '{}'", context, key);
    return object[std::string(key)];
}

void requireOnlyFields(const Json &object, std::initializer_list<std::string_view> allowed, std::string_view context) {
    if (!object.is_object())
        throw Exception("{} must be a JSON object", context);
    for (const auto &item : object.items()) {
        bool known = false;
        for (std::string_view field : allowed)
            known = known || item.key() == field;
        if (!known)
            throw Exception("{} uses unsupported field '{}'", context, item.key());
    }
}

int requireInt(const Json &value, std::string_view context) {
    if (!value.is_number_integer() && !value.is_number_unsigned())
        throw Exception("{} must be an integer", context);
    if (value.is_number_unsigned()) {
        uint64_t raw = value.get<uint64_t>();
        if (raw > static_cast<uint64_t>(std::numeric_limits<int>::max()))
            throw Exception("{} is out of range", context);
        return static_cast<int>(raw);
    }
    int64_t raw = value.get<int64_t>();
    if (raw < 0 || raw > std::numeric_limits<int>::max())
        throw Exception("{} must be a non-negative integer in range", context);
    return static_cast<int>(raw);
}

float requireNumber(const Json &value, std::string_view context) {
    if (!value.is_number())
        throw Exception("{} must be a number", context);
    double raw = value.get<double>();
    if (!std::isfinite(raw))
        throw Exception("{} must be a finite number", context);
    return static_cast<float>(raw);
}

std::string requireString(const Json &value, std::string_view context) {
    if (!value.is_string())
        throw Exception("{} must be a string", context);
    return value.get<std::string>();
}

bool isFinite(const Vec2f &value) {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

bool isFinite(const Vec3f &value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

struct Quaternion {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

struct NodeTransform {
    Vec3f translation;
    Quaternion rotation;
};

struct BufferView {
    int offset = 0;
    int length = 0;
    int stride = 0;
};

struct ImageData {
    int offset = 0;
    int length = 0;
    std::string name;
};

struct MaterialData {
    std::string name;
    int colorImage = -1;
    int normalImage = -1;
    int roughnessImage = -1;
};

struct AccessorView {
    const uint8_t *data = nullptr;
    int count = 0;
    int stride = 0;
    int componentSize = 0;
};

Vec3f rotateByQuaternion(const Quaternion &q, const Vec3f &v) {
    Vec3f u(q.x, q.y, q.z);
    Vec3f t(2.0f * (u.y * v.z - u.z * v.y),
            2.0f * (u.z * v.x - u.x * v.z),
            2.0f * (u.x * v.y - u.y * v.x));
    return v + t * q.w + Vec3f(u.y * t.z - u.z * t.y, u.z * t.x - u.x * t.z, u.x * t.y - u.y * t.x);
}

/**
 * Reads the subset of binary glTF 2.0 described in `GlbReader.h`.
 */
class GlbParser {
 public:
    GlbParser(const Blob &data, const ModelPlacement &placement, std::string_view sourcePath)
        : _data(data), _placement(placement), _sourcePath(sourcePath) {}

    StaticModel parse() {
        // Heading 0 points east and 90 points north. The converted glTF bow points north, so heading 90 is rotation 0.
        float angle = (_placement.heading - 90.0f) * static_cast<float>(M_PI) / 180.0f;
        _headingCos = std::cos(angle);
        _headingSin = std::sin(angle);

        readHeader();
        readJson();
        readBuffersAndViews();
        readImages();
        readTexturesAndSamplers();
        readMaterials();
        return readScene();
    }

 private:
    void readHeader();
    void readJson();
    void readBuffersAndViews();
    void readImages();
    void readTexturesAndSamplers();
    int textureSource(const Json &textureInfo, std::string_view context);
    void readMaterials();
    int accessorComponentType(int accessorIndex, std::string_view context);
    AccessorView loadAccessor(int accessorIndex, std::string_view expectedType, int expectedComponentType, std::string_view context);
    Blob imageBlob(int imageIndex, const char *kind);
    Vec3f toWorldPosition(const NodeTransform &transform, const Vec3f &local);
    Vec3f toWorldNormal(const NodeTransform &transform, const Vec3f &local);
    void readPrimitive(const Json &primitive, const NodeTransform &transform, std::string_view context,
                       std::vector<std::vector<StaticModelVertex>> *perMaterial);
    StaticModel readScene();

 private:
    const Blob &_data;
    const ModelPlacement &_placement;
    std::string_view _sourcePath;

    const uint8_t *_bytes = nullptr;
    size_t _size = 0;
    int _jsonOffset = 0;
    int _jsonLength = 0;
    int _binOffset = 0;
    int _binLength = 0;
    int _bufferLength = 0;
    Blob _binChunk;
    Json _root;

    float _headingCos = 1.0f;
    float _headingSin = 0.0f;

    std::vector<BufferView> _bufferViews;
    std::vector<ImageData> _images;
    std::vector<int> _textureSources;
    int _samplerCount = 0;
    std::vector<MaterialData> _materials;

    Vec3f _boundsMin;
    Vec3f _boundsMax;
    bool _hasGeometry = false;
};

void GlbParser::readHeader() {
    _bytes = static_cast<const uint8_t *>(_data.data());
    _size = _data.size();
    if (_size < 12 || _size > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw Exception("file is not a binary glTF");
    if (readU32(_bytes) != GLB_MAGIC)
        throw Exception("file is not a binary glTF");
    int version = static_cast<int>(readU32(_bytes + 4));
    if (version != GLB_VERSION)
        throw Exception("unsupported binary glTF version {}", version);
    uint32_t declaredLength = readU32(_bytes + 8);
    if (declaredLength != _size)
        throw Exception("file size {} does not match the declared GLB length {}", _size, declaredLength);

    struct Chunk {
        uint32_t type = 0;
        int offset = 0;
        int length = 0;
    };
    std::vector<Chunk> chunks;
    size_t position = 12;
    while (position < _size) {
        if (_size - position < 8)
            throw Exception("truncated GLB chunk header");
        uint32_t chunkLength = readU32(_bytes + position);
        uint32_t chunkType = readU32(_bytes + position + 4);
        position += 8;
        if (chunkLength > _size - position)
            throw Exception("truncated GLB chunk data");
        chunks.push_back({chunkType, static_cast<int>(position), static_cast<int>(chunkLength)});
        position += chunkLength;
    }

    if (chunks.empty() || chunks[0].type != GLB_CHUNK_JSON)
        throw Exception("missing JSON chunk");
    if (chunks.size() > 2 || (chunks.size() == 2 && chunks[1].type != GLB_CHUNK_BIN))
        throw Exception("unsupported GLB chunk layout");

    _jsonOffset = chunks[0].offset;
    _jsonLength = chunks[0].length;
    if (chunks.size() == 2) {
        _binOffset = chunks[1].offset;
        _binLength = chunks[1].length;
        _binChunk = _data.subBlob(_binOffset, _binLength).withDisplayPath(std::string(_sourcePath));
    }
}

void GlbParser::readJson() {
    try {
        std::string_view text(reinterpret_cast<const char *>(_bytes + _jsonOffset), _jsonLength);
        _root = Json::parse(text.begin(), text.end());
    } catch (const std::exception &e) {
        throw Exception("invalid JSON chunk: {}", e.what());
    }

    requireOnlyFields(_root, {"asset", "scene", "scenes", "nodes", "meshes", "materials", "textures", "images",
                              "samplers", "accessors", "bufferViews", "buffers"}, "GLB root");

    const Json &asset = requireMember(_root, "asset", "GLB root");
    requireOnlyFields(asset, {"version", "minVersion", "generator", "copyright"}, "asset");
    std::string version = requireString(requireMember(asset, "version", "asset"), "asset version");
    if (version != "2.0")
        throw Exception("unsupported glTF version '{}', only 2.0 is supported", version);
    if (asset.contains("minVersion") && requireString(asset["minVersion"], "asset minVersion") != "2.0")
        throw Exception("unsupported glTF minVersion '{}', only 2.0 is supported", asset["minVersion"].get<std::string>());
}

void GlbParser::readBuffersAndViews() {
    const Json &buffers = requireMember(_root, "buffers", "GLB root");
    if (!buffers.is_array() || buffers.size() != 1)
        throw Exception("only one embedded buffer is supported");
    requireOnlyFields(buffers[0], {"byteLength", "name"}, "buffer");
    int byteLength = requireInt(requireMember(buffers[0], "byteLength", "buffer"), "buffer byteLength");
    if (byteLength > _binLength)
        throw Exception("buffer byteLength {} is larger than the BIN chunk {}", byteLength, _binLength);
    _bufferLength = byteLength;

    const Json &views = requireMember(_root, "bufferViews", "GLB root");
    if (!views.is_array())
        throw Exception("bufferViews must be an array");
    _bufferViews.reserve(views.size());
    for (size_t i = 0; i < views.size(); i++) {
        std::string context = fmt::format("bufferView {}", i);
        const Json &view = views[i];
        requireOnlyFields(view, {"buffer", "byteOffset", "byteLength", "byteStride", "target", "name"}, context);
        int buffer = requireInt(requireMember(view, "buffer", context), fmt::format("{} buffer", context));
        if (buffer != 0)
            throw Exception("{} references buffer {}, only buffer 0 is supported", context, buffer);
        int offset = view.contains("byteOffset") ? requireInt(view["byteOffset"], fmt::format("{} byteOffset", context)) : 0;
        int length = requireInt(requireMember(view, "byteLength", context), fmt::format("{} byteLength", context));
        int stride = view.contains("byteStride") ? requireInt(view["byteStride"], fmt::format("{} byteStride", context)) : 0;
        if (static_cast<int64_t>(offset) + length > _bufferLength)
            throw Exception("{} lies outside the buffer", context);
        _bufferViews.push_back({offset, length, stride});
    }
}

void GlbParser::readImages() {
    const Json &images = requireMember(_root, "images", "GLB root");
    if (!images.is_array() || images.empty())
        throw Exception("model has no images");
    _images.reserve(images.size());
    for (size_t i = 0; i < images.size(); i++) {
        std::string context = fmt::format("image {}", i);
        const Json &image = images[i];
        requireOnlyFields(image, {"name", "mimeType", "bufferView"}, context);
        std::string mimeType = requireString(requireMember(image, "mimeType", context), fmt::format("{} mimeType", context));
        if (mimeType != "image/png")
            throw Exception("{} has mime type '{}', only image/png is supported", context, mimeType);
        int viewIndex = requireInt(requireMember(image, "bufferView", context), fmt::format("{} bufferView", context));
        if (viewIndex < 0 || static_cast<size_t>(viewIndex) >= _bufferViews.size())
            throw Exception("{} references missing bufferView {}", context, viewIndex);
        const BufferView &view = _bufferViews[viewIndex];
        if (view.stride != 0 || view.length < static_cast<int>(PNG_SIGNATURE_SIZE))
            throw Exception("{} is not a valid PNG buffer view", context);
        if (std::memcmp(_bytes + _binOffset + view.offset, PNG_SIGNATURE, PNG_SIGNATURE_SIZE) != 0)
            throw Exception("{} is not a PNG image", context);

        ImageData data;
        data.offset = view.offset;
        data.length = view.length;
        data.name = image.contains("name") ? requireString(image["name"], fmt::format("{} name", context)) : fmt::format("image {}", i);
        _images.push_back(std::move(data));
    }
}

void GlbParser::readTexturesAndSamplers() {
    if (_root.contains("samplers")) {
        const Json &samplers = _root["samplers"];
        if (!samplers.is_array())
            throw Exception("samplers must be an array");
        for (size_t i = 0; i < samplers.size(); i++) {
            std::string context = fmt::format("sampler {}", i);
            const Json &sampler = samplers[i];
            requireOnlyFields(sampler, {"magFilter", "minFilter", "wrapS", "wrapT", "name"}, context);
            for (const char *key : {"wrapS", "wrapT"}) {
                if (sampler.contains(key) && requireInt(sampler[key], fmt::format("{} {}", context, key)) != TEXTURE_WRAP_REPEAT)
                    throw Exception("{} uses a wrap mode other than REPEAT", context);
            }
            for (const char *key : {"magFilter", "minFilter"}) {
                if (!sampler.contains(key))
                    continue;
                int filter = requireInt(sampler[key], fmt::format("{} {}", context, key));
                if (filter != 9728 && filter != 9729 && filter != 9984 && filter != 9985 && filter != 9986 && filter != 9987)
                    throw Exception("{} has unsupported filter {}", context, filter);
            }
        }
    }
    _samplerCount = _root.contains("samplers") ? static_cast<int>(_root["samplers"].size()) : 0;

    const Json &textures = requireMember(_root, "textures", "GLB root");
    if (!textures.is_array() || textures.empty())
        throw Exception("model has no textures");
    _textureSources.reserve(textures.size());
    for (size_t i = 0; i < textures.size(); i++) {
        std::string context = fmt::format("texture {}", i);
        const Json &texture = textures[i];
        requireOnlyFields(texture, {"sampler", "source", "name"}, context);
        int source = requireInt(requireMember(texture, "source", context), fmt::format("{} source", context));
        if (source < 0 || static_cast<size_t>(source) >= _images.size())
            throw Exception("{} references missing image {}", context, source);
        if (texture.contains("sampler")) {
            int sampler = requireInt(texture["sampler"], fmt::format("{} sampler", context));
            if (sampler < 0 || sampler >= _samplerCount)
                throw Exception("{} references missing sampler {}", context, sampler);
        }
        _textureSources.push_back(source);
    }
}

int GlbParser::textureSource(const Json &textureInfo, std::string_view context) {
    requireOnlyFields(textureInfo, {"index", "texCoord"}, context);
    if (textureInfo.contains("texCoord") && requireInt(textureInfo["texCoord"], fmt::format("{} texCoord", context)) != 0)
        throw Exception("{} uses a texture coordinate set other than TEXCOORD_0", context);
    int textureIndex = requireInt(requireMember(textureInfo, "index", context), fmt::format("{} index", context));
    if (textureIndex < 0 || static_cast<size_t>(textureIndex) >= _textureSources.size())
        throw Exception("{} references missing texture {}", context, textureIndex);
    return _textureSources[textureIndex];
}

void GlbParser::readMaterials() {
    const Json &materials = requireMember(_root, "materials", "GLB root");
    if (!materials.is_array() || materials.empty())
        throw Exception("model has no materials");
    _materials.reserve(materials.size());
    for (size_t i = 0; i < materials.size(); i++) {
        std::string context = fmt::format("material {}", i);
        const Json &material = materials[i];
        requireOnlyFields(material, {"name", "normalTexture", "pbrMetallicRoughness"}, context);

        MaterialData data;
        data.name = material.contains("name") ? requireString(material["name"], fmt::format("{} name", context)) : fmt::format("material {}", i);

        std::string pbrContext = fmt::format("{} pbrMetallicRoughness", context);
        const Json &pbr = requireMember(material, "pbrMetallicRoughness", context);
        requireOnlyFields(pbr, {"baseColorTexture", "metallicRoughnessTexture"}, pbrContext);
        data.colorImage = textureSource(requireMember(pbr, "baseColorTexture", pbrContext), fmt::format("{} baseColorTexture", context));
        data.roughnessImage = textureSource(requireMember(pbr, "metallicRoughnessTexture", pbrContext),
                                            fmt::format("{} metallicRoughnessTexture", context));
        data.normalImage = textureSource(requireMember(material, "normalTexture", context), fmt::format("{} normalTexture", context));
        _materials.push_back(std::move(data));
    }
}

int GlbParser::accessorComponentType(int accessorIndex, std::string_view context) {
    const Json &accessors = requireMember(_root, "accessors", "GLB root");
    if (!accessors.is_array() || accessorIndex < 0 || static_cast<size_t>(accessorIndex) >= accessors.size())
        throw Exception("{} references missing accessor {}", context, accessorIndex);
    return requireInt(requireMember(accessors[accessorIndex], "componentType", "accessor"), "accessor componentType");
}

AccessorView GlbParser::loadAccessor(int accessorIndex, std::string_view expectedType, int expectedComponentType, std::string_view context) {
    const Json &accessors = requireMember(_root, "accessors", "GLB root");
    if (!accessors.is_array() || accessorIndex < 0 || static_cast<size_t>(accessorIndex) >= accessors.size())
        throw Exception("{} references missing accessor {}", context, accessorIndex);

    std::string accessorContext = fmt::format("{} accessor {}", context, accessorIndex);
    const Json &accessor = accessors[accessorIndex];
    requireOnlyFields(accessor, {"bufferView", "byteOffset", "componentType", "count", "type", "min", "max", "normalized", "name"},
                      accessorContext);

    std::string type = requireString(requireMember(accessor, "type", accessorContext), fmt::format("{} type", accessorContext));
    if (type != expectedType)
        throw Exception("{} has type '{}', expected '{}'", accessorContext, type, expectedType);
    int componentType = requireInt(requireMember(accessor, "componentType", accessorContext), fmt::format("{} componentType", accessorContext));
    if (componentType != expectedComponentType)
        throw Exception("{} has componentType {}, expected {}", accessorContext, componentType, expectedComponentType);
    if (accessor.contains("normalized") && (!accessor["normalized"].is_boolean() || accessor["normalized"].get<bool>()))
        throw Exception("{} uses normalized values, which are not supported", accessorContext);

    int count = requireInt(requireMember(accessor, "count", accessorContext), fmt::format("{} count", accessorContext));
    int viewIndex = requireInt(requireMember(accessor, "bufferView", accessorContext), fmt::format("{} bufferView", accessorContext));
    if (viewIndex < 0 || static_cast<size_t>(viewIndex) >= _bufferViews.size())
        throw Exception("{} references missing bufferView {}", accessorContext, viewIndex);
    int accessorOffset = accessor.contains("byteOffset") ? requireInt(accessor["byteOffset"], fmt::format("{} byteOffset", accessorContext)) : 0;

    int componentSize = componentType == COMPONENT_FLOAT || componentType == COMPONENT_UNSIGNED_INT ? 4 : 2;
    int componentCount = type == "VEC3" ? 3 : (type == "VEC2" ? 2 : 1);
    int elementSize = componentSize * componentCount;
    const BufferView &view = _bufferViews[viewIndex];
    int stride = view.stride > 0 ? view.stride : elementSize;
    if (stride < elementSize)
        throw Exception("{} byteStride {} is smaller than the element size {}", accessorContext, stride, elementSize);
    if (accessorOffset > view.length)
        throw Exception("{} lies outside its bufferView", accessorContext);
    if (count > 0 && static_cast<int64_t>(count - 1) * stride + elementSize > view.length - accessorOffset)
        throw Exception("{} lies outside its bufferView", accessorContext);

    AccessorView result;
    result.data = _bytes + _binOffset + view.offset + accessorOffset;
    result.count = count;
    result.stride = stride;
    result.componentSize = componentSize;
    return result;
}

Blob GlbParser::imageBlob(int imageIndex, const char *kind) {
    if (imageIndex < 0 || static_cast<size_t>(imageIndex) >= _images.size())
        throw Exception("missing image {}", imageIndex);
    const ImageData &image = _images[imageIndex];
    return _binChunk.subBlob(image.offset, image.length).withDisplayPath(
        fmt::format("{} {} {} texture", _sourcePath, image.name, kind));
}

Vec3f GlbParser::toWorldPosition(const NodeTransform &transform, const Vec3f &local) {
    Vec3f p = rotateByQuaternion(transform.rotation, local) + transform.translation;
    Vec3f engine(p.x, -p.z, p.y);
    float x = engine.x * _placement.scale;
    float y = engine.y * _placement.scale;
    float z = engine.z * _placement.scale;
    Vec3f rotated(x * _headingCos - y * _headingSin, x * _headingSin + y * _headingCos, z);
    return rotated + _placement.position;
}

Vec3f GlbParser::toWorldNormal(const NodeTransform &transform, const Vec3f &local) {
    Vec3f n = rotateByQuaternion(transform.rotation, local);
    Vec3f engine(n.x, -n.z, n.y);
    Vec3f rotated(engine.x * _headingCos - engine.y * _headingSin, engine.x * _headingSin + engine.y * _headingCos, engine.z);
    float lengthSq = rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z;
    if (lengthSq < 1e-12f)
        throw Exception("model contains a zero-length normal");
    float invLength = 1.0f / std::sqrt(lengthSq);
    return rotated * invLength;
}

void GlbParser::readPrimitive(const Json &primitive, const NodeTransform &transform, std::string_view context,
                              std::vector<std::vector<StaticModelVertex>> *perMaterial) {
    requireOnlyFields(primitive, {"attributes", "indices", "material", "mode"}, context);
    if (primitive.contains("mode") && requireInt(primitive["mode"], fmt::format("{} mode", context)) != PRIMITIVE_MODE_TRIANGLES)
        throw Exception("{} uses a primitive mode other than TRIANGLES", context);

    int materialIndex = requireInt(requireMember(primitive, "material", context), fmt::format("{} material", context));
    if (materialIndex < 0 || static_cast<size_t>(materialIndex) >= _materials.size())
        throw Exception("{} references missing material {}", context, materialIndex);

    std::string attributesContext = fmt::format("{} attributes", context);
    const Json &attributes = requireMember(primitive, "attributes", context);
    requireOnlyFields(attributes, {"POSITION", "NORMAL", "TEXCOORD_0"}, attributesContext);
    int positionAccessor = requireInt(requireMember(attributes, "POSITION", attributesContext), fmt::format("{} POSITION", attributesContext));
    int normalAccessor = requireInt(requireMember(attributes, "NORMAL", attributesContext), fmt::format("{} NORMAL", attributesContext));
    int uvAccessor = requireInt(requireMember(attributes, "TEXCOORD_0", attributesContext), fmt::format("{} TEXCOORD_0", attributesContext));

    AccessorView positions = loadAccessor(positionAccessor, "VEC3", COMPONENT_FLOAT, context);
    AccessorView normals = loadAccessor(normalAccessor, "VEC3", COMPONENT_FLOAT, context);
    AccessorView uvs = loadAccessor(uvAccessor, "VEC2", COMPONENT_FLOAT, context);
    if (positions.count != normals.count || positions.count != uvs.count)
        throw Exception("{} attribute counts differ", context);

    int indexAccessor = requireInt(requireMember(primitive, "indices", context), fmt::format("{} indices", context));
    int indexComponentType = accessorComponentType(indexAccessor, context);
    if (indexComponentType != COMPONENT_UNSIGNED_SHORT && indexComponentType != COMPONENT_UNSIGNED_INT)
        throw Exception("{} indices use unsupported component type {}", context, indexComponentType);
    AccessorView indices = loadAccessor(indexAccessor, "SCALAR", indexComponentType, context);
    if (indices.count % 3 != 0)
        throw Exception("{} index count {} is not a multiple of 3", context, indices.count);

    std::vector<StaticModelVertex> &vertices = (*perMaterial)[materialIndex];
    for (int index = 0; index < indices.count; index += 3) {
        for (int corner = 0; corner < 3; corner++) {
            size_t indexOffset = static_cast<size_t>(index + corner) * indices.stride;
            uint32_t vertexIndex = indices.componentSize == 2 ? readU16(indices.data + indexOffset) : readU32(indices.data + indexOffset);
            if (vertexIndex >= static_cast<uint32_t>(positions.count))
                throw Exception("{} references vertex {} out of range", context, vertexIndex);

            const uint8_t *positionPtr = positions.data + static_cast<size_t>(vertexIndex) * positions.stride;
            const uint8_t *normalPtr = normals.data + static_cast<size_t>(vertexIndex) * normals.stride;
            const uint8_t *uvPtr = uvs.data + static_cast<size_t>(vertexIndex) * uvs.stride;

            Vec3f localPosition(readFloat32(positionPtr), readFloat32(positionPtr + 4), readFloat32(positionPtr + 8));
            Vec3f localNormal(readFloat32(normalPtr), readFloat32(normalPtr + 4), readFloat32(normalPtr + 8));
            Vec2f localUv(readFloat32(uvPtr), readFloat32(uvPtr + 4));
            if (!isFinite(localPosition) || !isFinite(localNormal) || !isFinite(localUv))
                throw Exception("{} contains a non-finite vertex value", context);

            StaticModelVertex vertex;
            vertex.position = toWorldPosition(transform, localPosition);
            vertex.normal = toWorldNormal(transform, localNormal);
            vertex.texcoord = localUv;
            vertices.push_back(vertex);

            _boundsMin.x = std::min(_boundsMin.x, vertex.position.x);
            _boundsMin.y = std::min(_boundsMin.y, vertex.position.y);
            _boundsMin.z = std::min(_boundsMin.z, vertex.position.z);
            _boundsMax.x = std::max(_boundsMax.x, vertex.position.x);
            _boundsMax.y = std::max(_boundsMax.y, vertex.position.y);
            _boundsMax.z = std::max(_boundsMax.z, vertex.position.z);
            _hasGeometry = true;
        }
    }
}

StaticModel GlbParser::readScene() {
    const Json &scenes = requireMember(_root, "scenes", "GLB root");
    if (!scenes.is_array() || scenes.empty())
        throw Exception("model has no scenes");
    int sceneIndex = _root.contains("scene") ? requireInt(_root["scene"], "scene") : 0;
    if (sceneIndex < 0 || static_cast<size_t>(sceneIndex) >= scenes.size())
        throw Exception("scene {} is out of range", sceneIndex);

    const Json &scene = scenes[sceneIndex];
    requireOnlyFields(scene, {"name", "nodes"}, "scene");
    const Json &sceneNodes = requireMember(scene, "nodes", "scene");
    if (!sceneNodes.is_array())
        throw Exception("scene nodes must be an array");

    const Json &nodes = requireMember(_root, "nodes", "GLB root");
    if (!nodes.is_array())
        throw Exception("nodes must be an array");
    const Json &meshes = requireMember(_root, "meshes", "GLB root");
    if (!meshes.is_array())
        throw Exception("meshes must be an array");

    _boundsMin = Vec3f(std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    _boundsMax = Vec3f(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
    std::vector<std::vector<StaticModelVertex>> perMaterial(_materials.size());

    for (size_t i = 0; i < sceneNodes.size(); i++) {
        int nodeIndex = requireInt(sceneNodes[i], fmt::format("scene node {}", i));
        if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= nodes.size())
            throw Exception("scene references missing node {}", nodeIndex);

        std::string context = fmt::format("node {}", nodeIndex);
        const Json &node = nodes[nodeIndex];
        requireOnlyFields(node, {"name", "mesh", "translation", "rotation"}, context);

        int meshIndex = requireInt(requireMember(node, "mesh", context), fmt::format("{} mesh", context));
        if (meshIndex < 0 || static_cast<size_t>(meshIndex) >= meshes.size())
            throw Exception("{} references missing mesh {}", context, meshIndex);

        NodeTransform transform;
        if (node.contains("translation")) {
            const Json &translation = node["translation"];
            if (!translation.is_array() || translation.size() != 3)
                throw Exception("{} translation must be an array of 3 numbers", context);
            transform.translation = Vec3f(requireNumber(translation[0], fmt::format("{} translation", context)),
                                          requireNumber(translation[1], fmt::format("{} translation", context)),
                                          requireNumber(translation[2], fmt::format("{} translation", context)));
        }
        if (node.contains("rotation")) {
            const Json &rotation = node["rotation"];
            if (!rotation.is_array() || rotation.size() != 4)
                throw Exception("{} rotation must be an array of 4 numbers", context);
            Quaternion q;
            q.x = requireNumber(rotation[0], fmt::format("{} rotation", context));
            q.y = requireNumber(rotation[1], fmt::format("{} rotation", context));
            q.z = requireNumber(rotation[2], fmt::format("{} rotation", context));
            q.w = requireNumber(rotation[3], fmt::format("{} rotation", context));
            float lengthSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
            if (lengthSq < 1e-12f)
                throw Exception("{} rotation is not a valid quaternion", context);
            float invLength = 1.0f / std::sqrt(lengthSq);
            transform.rotation = {q.x * invLength, q.y * invLength, q.z * invLength, q.w * invLength};
        }

        std::string meshContext = fmt::format("{} mesh {}", context, meshIndex);
        const Json &mesh = meshes[meshIndex];
        requireOnlyFields(mesh, {"name", "primitives"}, meshContext);
        const Json &primitives = requireMember(mesh, "primitives", meshContext);
        if (!primitives.is_array())
            throw Exception("{} primitives must be an array", meshContext);
        for (size_t primitiveIndex = 0; primitiveIndex < primitives.size(); primitiveIndex++) {
            readPrimitive(primitives[primitiveIndex], transform, fmt::format("{} primitive {}", meshContext, primitiveIndex), &perMaterial);
        }
    }

    if (!_hasGeometry)
        throw Exception("model contains no triangles");

    StaticModel model;
    model.path = std::string(_sourcePath);
    model.boundsMin = _boundsMin;
    model.boundsMax = _boundsMax;

    for (size_t materialIndex = 0; materialIndex < _materials.size(); materialIndex++) {
        if (perMaterial[materialIndex].empty())
            continue;

        const MaterialData &material = _materials[materialIndex];
        StaticModelMaterial out;
        out.name = material.name;
        out.colorPng = imageBlob(material.colorImage, "color");
        out.normalPng = imageBlob(material.normalImage, "normal");
        out.roughnessPng = imageBlob(material.roughnessImage, "roughness");
        model.materials.push_back(std::move(out));

        StaticModelBatch batch;
        batch.material = static_cast<int>(model.materials.size()) - 1;
        batch.vertices = std::move(perMaterial[materialIndex]);
        model.batches.push_back(std::move(batch));
    }

    return model;
}

} // namespace

std::optional<StaticModel> parseGlbModel(const Blob &data, const ModelPlacement &placement, std::string_view sourcePath,
                                         std::string *error) {
    try {
        GlbParser parser(data, placement, sourcePath);
        return parser.parse();
    } catch (const std::exception &e) {
        if (error)
            *error = e.what();
        return std::nullopt;
    }
}
