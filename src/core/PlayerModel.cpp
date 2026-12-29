#include "core/PlayerModel.h"

#include "core/Util.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace re1 {
namespace {

constexpr size_t kMaxFile = 0x80000;      // the game's PLAYER_MODEL_MAX_FILE
constexpr size_t kMaxMesh = 0x40000 - 16 * 0x7C;   // PLAYER_MODEL_BUFFER less the joints
constexpr int kJoints = 15;
constexpr int kAnimations = 35;
constexpr uint32_t kPacket = 0x34000609;

struct Layout {
    size_t skeleton, animations, mesh, texture, end;
};

bool findLayout(const std::vector<uint8_t>& d, Layout* l) {
    const size_t n = d.size();
    l->end = n & ~(size_t)3;
    if (l->end < 0x40) return false;
    l->end -= 0x14;
    size_t at[5];
    for (int i = 1; i < 5; ++i) at[i] = readU32(d.data(), n, l->end + 4 * i) & ~3u;
    l->skeleton = at[1];
    l->animations = at[2];
    l->mesh = at[3];
    l->texture = at[4];
    return at[1] < at[2] && at[2] < at[3] && at[3] < at[4] && at[4] + 0x20 < l->end &&
           at[1] + 8 <= at[2] && at[2] + 4 <= at[3] && at[3] + 12 <= at[4];
}

int16_t readS16(const std::vector<uint8_t>& d, size_t at) {
    return (int16_t)readU16(d.data(), d.size(), at);
}

// The game's RotMatrix (0x00409df0), in the Y-up space its meshes are drawn in.
void rotation(float x, float y, float z, float m[9]) {
    x = -x;
    z = -z;
    const float sx = std::sin(x), cx = std::cos(x), sy = std::sin(y), cy = std::cos(y),
                sz = std::sin(z), cz = std::cos(z);
    const float r[9] = {cz * cy,                -cy * sz,               sy,
                        sx * sy * cz + cx * sz, cx * cz - sx * sz * sy, -sx * cy,
                        sx * sz - cx * sy * cz, sz * sy * cx + sx * cz, cx * cy};
    std::copy(r, r + 9, m);
}

struct Pose {
    float r[9], t[3];
    void apply(const float v[3], float out[3], bool point) const {
        for (int i = 0; i < 3; ++i)
            out[i] = r[3 * i] * v[0] + r[3 * i + 1] * v[1] + r[3 * i + 2] * v[2] +
                     (point ? t[i] : 0.0f);
    }
};

Pose compose(const Pose& a, const Pose& b) {
    Pose o;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            o.r[3 * i + j] = a.r[3 * i] * b.r[j] + a.r[3 * i + 1] * b.r[3 + j] +
                             a.r[3 * i + 2] * b.r[6 + j];
    a.apply(b.t, o.t, true);
    return o;
}

const float kPi = 3.14159265f;

void put32(std::vector<uint8_t>* d, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) (*d)[at + i] = (uint8_t)(v >> (8 * i));
}

// Whether the player's animations are all there: the game counts on their frames.
bool sameAnimations(const std::vector<uint8_t>& a, const Layout& la,
                    const std::vector<uint8_t>& b, const Layout& lb) {
    if (readU16(a.data(), a.size(), la.animations + 2) / 4 < kAnimations) return false;
    for (int i = 0; i < kAnimations; ++i)
        if (readU16(a.data(), a.size(), la.animations + 4 * i) !=
            readU16(b.data(), b.size(), lb.animations + 4 * i))
            return false;
    return true;
}

// The joints in an order that has parents first, each with its parent.
std::vector<std::pair<int, int>> hierarchy(const std::vector<uint8_t>& d, const Layout& l) {
    const uint8_t* p = d.data();
    const size_t n = d.size();
    // Per joint a child count and where its list of children is.
    const size_t tree = l.skeleton + (readU16(p, n, l.skeleton) & ~3u);
    std::vector<bool> seen(kJoints, false);
    std::vector<std::pair<int, int>> order = {{0, -1}};
    seen[0] = true;
    for (size_t i = 0; i < order.size(); ++i) {
        const int j = order[i].first;
        const size_t list = tree + readU16(p, n, tree + 4 * j + 2);
        const int count = tree + 4 * j < n ? p[tree + 4 * j] : 0;
        for (int c = 0; c < count && list + c < n; ++c) {
            const int child = p[list + c];
            if (child >= kJoints || seen[child]) continue;
            seen[child] = true;
            order.push_back({child, j});
        }
    }
    return order;
}

// How far below the hips the mesh reaches, limbs hanging: the soles.
int soleDepth(const std::vector<uint8_t>& d, const Layout& l) {
    int depth[kJoints] = {}, lowest = 0;
    for (const auto& j : hierarchy(d, l)) {
        if (j.second >= 0) depth[j.first] = depth[j.second] + readS16(d, l.skeleton + 10 + 6 * j.first);
        const size_t part = l.mesh + 12 + 28 * (size_t)j.first;
        const size_t at = l.mesh + 12 + (size_t)readU32(d.data(), d.size(), part);
        const uint32_t count = std::min(readU32(d.data(), d.size(), part + 4), 0x8000u);
        for (uint32_t v = 0; v < count; ++v)
            lowest = std::max(lowest, depth[j.first] + readS16(d, at + 8 * (size_t)v + 2));
    }
    return lowest;
}

}  // namespace

void completePlayerModel(std::vector<uint8_t>* emd, const std::vector<uint8_t>& player) {
    const std::vector<uint8_t>& d = *emd;
    const size_t n = d.size();
    Layout l, pl;
    if (!checkPlayerModel(player, nullptr) || !findLayout(player, &pl) || !findLayout(d, &l) ||
        readU16(d.data(), n, l.skeleton + 4) != kJoints)
        return;
    const uint32_t parts = readU32(d.data(), n, l.mesh + 8);
    const bool animated = sameAnimations(d, l, player, pl);
    if ((animated && parts != kJoints) || parts < kJoints || parts > 64 ||
        l.mesh + 12 + 28 * (size_t)parts > l.texture)
        return;

    // Skeleton and animations.
    const std::vector<uint8_t>& motion = animated ? d : player;
    const Layout& ml = animated ? l : pl;
    std::vector<uint8_t> out(motion.begin(), motion.begin() + ml.mesh);
    if (!animated)
        std::copy(d.begin() + l.skeleton + 8, d.begin() + l.skeleton + 8 + 6 * kJoints,
                  out.begin() + ml.skeleton + 8);
    // The key frames place the hips; someone with longer legs has them higher.
    const auto keyFrames = [](const std::vector<uint8_t>& m, const Layout& at) {
        return at.skeleton + (size_t)(readU16(m.data(), m.size(), at.skeleton + 2) & ~3u);
    };
    const int own = soleDepth(d, l), stock = soleDepth(player, pl);
    if (!animated && own > 0 && stock > 0 && own * 2 > stock && stock * 2 > own)
        for (size_t at = keyFrames(motion, ml); at + 104 <= ml.animations; at += 104) {
            const int y = readS16(out, at + 2) * own / stock;
            out[at + 2] = (uint8_t)y;
            out[at + 3] = (uint8_t)(y >> 8);
        }

    // Mesh, with the stock model's sixteenth part behind it when it has none.
    // Offsets count from the part table, which grows by one row.
    std::vector<uint8_t> mesh(d.begin() + l.mesh, d.begin() + l.texture);
    if (parts == kJoints) {
        const size_t row = 12 + 28 * kJoints, from = pl.mesh + 12;
        uint32_t o[7];
        for (int k = 0; k < 7; ++k) o[k] = readU32(player.data(), player.size(), pl.mesh + row + 4 * k);
        for (int i = 0; i < kJoints; ++i)
            for (int k = 0; k < 6; k += 2)
                put32(&mesh, 12 + 28 * i + 4 * k,
                      readU32(mesh.data(), mesh.size(), 12 + 28 * i + 4 * k) + 28);
        mesh.insert(mesh.begin() + row, 28, 0);
        const size_t sizes[3] = {8, 8, 28};
        for (int k = 0; k < 6; k += 2) {
            put32(&mesh, row + 4 * k, (uint32_t)(mesh.size() - 12));
            put32(&mesh, row + 4 * k + 4, o[k + 1]);
            const auto src = player.begin() + from + o[k];
            mesh.insert(mesh.end(), src, src + o[k + 1] * sizes[k / 2]);
        }
        put32(&mesh, 8, kJoints + 1);
        put32(&mesh, 0, (uint32_t)mesh.size());
    }
    const size_t meshAt = out.size();
    out.insert(out.end(), mesh.begin(), mesh.end());
    const size_t textureAt = out.size();
    out.insert(out.end(), d.begin() + l.texture, d.begin() + l.end);
    const size_t dir = out.size();
    out.resize(dir + 0x14, 0);
    put32(&out, dir + 4, (uint32_t)ml.skeleton);
    put32(&out, dir + 8, (uint32_t)ml.animations);
    put32(&out, dir + 12, (uint32_t)meshAt);
    put32(&out, dir + 16, (uint32_t)textureAt);
    *emd = std::move(out);
}

bool checkPlayerModel(const std::vector<uint8_t>& d, std::string* why) {
    auto no = [&](const char* what) {
        if (why) *why = what;
        return false;
    };
    const char* const other = "is not a player model of this game";
    Layout l;
    const uint8_t* p = d.data();
    const size_t n = d.size();
    if (!findLayout(d, &l)) return no(other);
    if (n > kMaxFile) return no("is too large for the game");
    if (readU16(p, n, l.skeleton + 4) != kJoints) return no("does not have a player's 15 joints");
    if (readU16(p, n, l.skeleton + 6) != 12 + kJoints * 6 + 2) return no(other);
    if (readU16(p, n, l.animations + 2) / 4 < kAnimations)
        return no("does not have a player's animations");

    const uint32_t objects = readU32(p, n, l.mesh + 8);
    const size_t room = l.texture - l.mesh - 12;
    if (objects > 64 || objects * 28 > room) return no(other);
    if (objects < kJoints + 1) return no("does not have a player's 16 mesh parts");
    for (uint32_t i = 0; i < objects; ++i) {
        uint32_t o[6];
        for (int k = 0; k < 6; ++k) o[k] = readU32(p, n, l.mesh + 12 + 28 * i + 4 * k);
        if (o[1] > room / 8 || o[3] > room / 8 || o[5] > room / 28 || o[0] > room - o[1] * 8 ||
            o[2] > room - o[3] * 8 || o[4] > room - o[5] * 28 || ((o[0] | o[2] | o[4]) & 3))
            return no("has a damaged mesh");
        for (uint32_t k = 0; k < o[5]; ++k) {
            const size_t pk = l.mesh + 12 + o[4] + 28 * k;
            if (readU32(p, n, pk) != kPacket)
                return no("has polygons that are not textured triangles");
            for (int c = 0; c < 3; ++c)
                if (readU16(p, n, pk + 18 + 4 * c) >= o[1] || readU16(p, n, pk + 16 + 4 * c) >= o[3])
                    return no("has a damaged mesh");
        }
    }
    const size_t t = l.texture, timRoom = l.end - t;
    const uint32_t clut = readU32(p, n, t + 8);
    if (readU32(p, n, t) != 0x10 || readU32(p, n, t + 4) != 9 || (clut & 3) || clut < 12 + 512 ||
        clut > timRoom - 20 || readU16(p, n, t + 16) != 256 || readU16(p, n, t + 18) < 1 ||
        12u + 512u * readU16(p, n, t + 18) > clut)
        return no("does not have a 256-colour texture");
    const size_t image = t + 8 + clut;
    const uint32_t h = readU16(p, n, image + 10);
    if (readU16(p, n, image + 8) != 128 || h < 256 || 256u * h > timRoom - 8 - clut - 12)
        return no("does not have a texture 256 pixels wide");
    if (l.texture > kMaxMesh) return no("has too many polygons for the game");
    return true;
}

bool PlayerModel::load(const std::vector<uint8_t>& d, std::string* why) {
    *this = PlayerModel();
    if (!checkPlayerModel(d, why)) return false;
    Layout l;
    findLayout(d, &l);
    const uint8_t* p = d.data();
    const size_t n = d.size();

    // Skeleton: joint offsets at +8, then the hierarchy.
    m_joints.resize(kJoints);
    for (int j = 0; j < kJoints; ++j)
        for (int k = 0; k < 3; ++k)
            m_joints[j].offset[k] = readS16(d, l.skeleton + 8 + 6 * j + 2 * k) * (k == 1 ? -1.0f : 1.0f);
    for (const auto& j : hierarchy(d, l)) {
        m_order.push_back(j.first);
        m_joints[j.first].parent = j.second;
    }

    // Animation 0, standing: {frame, ticks} pairs into the skeleton's key frames.
    const size_t keys = l.skeleton + (readS16(d, l.skeleton + 2) / 4) * 4;
    const int frameSize = readU16(p, n, l.skeleton + 6);
    const int frames = readU16(p, n, l.animations);
    const size_t list = l.animations + (readU16(p, n, l.animations + 2) & ~3u);
    for (int f = 0; f < std::max(1, std::min(frames, 512)); ++f) {
        Frame fr;
        const size_t at = keys + (size_t)readU16(p, n, list + 4 * f) * frameSize;
        fr.ticks = std::max(1, readU16(p, n, list + 4 * f + 2) & 0xFF);
        for (int k = 0; k < 3; ++k) fr.root[k] = readS16(d, at + 2 * k) * (k == 1 ? -1.0f : 1.0f);
        for (int k = 0; k < 3 * kJoints; ++k)
            fr.angles.push_back(readS16(d, at + 12 + 2 * k) * kPi / 2048);
        m_standing.push_back(fr);
    }

    const size_t image = l.texture + 8 + readU32(p, n, l.texture + 8);
    const int rows = readU16(p, n, l.texture + 18);
    m_skinW = 256;
    m_skinH = readU16(p, n, image + 10);

    // One object per joint; the sixteenth, a magazine, only shows in a reload.
    for (int j = 0; j < kJoints; ++j) {
        const size_t o = l.mesh + 12 + 28 * j;
        const size_t base = l.mesh + 12;
        const size_t vertices = base + readU32(p, n, o), normals = base + readU32(p, n, o + 8),
                     packets = base + readU32(p, n, o + 16);
        const uint32_t count = readU32(p, n, o + 20);
        for (uint32_t i = 0; i < count; ++i) {
            const size_t pk = packets + 28 * i;
            Triangle t;
            t.joint = j;
            const int page = readU16(p, n, pk + 10) & 1;
            const int down = m_skinH > 256 ? readU16(p, n, pk + 14) * 256 : 0;
            for (int c = 0; c < 3; ++c) {
                const size_t v = vertices + 8 * readU16(p, n, pk + 18 + 4 * c);
                const size_t nn = normals + 8 * readU16(p, n, pk + 16 + 4 * c);
                for (int k = 0; k < 3; ++k) {
                    const float flip = k == 1 ? -1.0f : 1.0f;
                    t.p[c][k] = readS16(d, v + 2 * k) * flip;
                    t.n[c][k] = readS16(d, nn + 2 * k) * flip / 4096;
                }
                t.uv[c][0] = (p[pk + 4 + 4 * c] + 128 * page) / 256.0f;
                t.uv[c][1] = (float)(p[pk + 5 + 4 * c] + down) / m_skinH;
            }
            m_triangles.push_back(t);
        }
    }

    // One picture: each 128-texel page in its CLUT row's colours.
    m_skin.resize((size_t)m_skinW * m_skinH * 4);
    for (int y = 0; y < m_skinH; ++y)
        for (int x = 0; x < m_skinW; ++x) {
            const int index = p[image + 12 + (size_t)y * m_skinW + x];
            const uint16_t c =
                readU16(p, n, l.texture + 20 + 512 * (size_t)std::min(x / 128, rows - 1) + 2 * index);
            uint8_t* o = &m_skin[((size_t)y * m_skinW + x) * 4];
            for (int k = 0; k < 3; ++k) o[k] = (uint8_t)(((c >> (5 * k)) & 31) * 255 / 31);
            o[3] = c == 0 ? 0 : 255;
        }
    return true;
}

void PlayerModel::setSkin(std::vector<uint8_t> rgba, int width, int height) {
    if (width <= 0 || height <= 0 || rgba.size() < (size_t)width * height * 4) return;
    m_skin = std::move(rgba);
    m_skinW = width;
    m_skinH = height;
}

void PlayerModel::render(const View& view, int width, int height, std::vector<uint32_t>* out) const {
    out->assign((size_t)std::max(0, width) * std::max(0, height), 0);
    if (!loaded() || width <= 0 || height <= 0) return;

    int total = 0;
    for (const Frame& f : m_standing) total += f.ticks;
    int tick = view.tick % total;
    const Frame* frame = &m_standing[0];
    for (const Frame& f : m_standing) {
        frame = &f;
        if ((tick -= f.ticks) < 0) break;
    }

    Pose body;
    // The camera is on +Z looking back, so the figure faces it at half a turn
    // from where the game's angle 0 points it (+X).
    rotation(0, (float)(view.yaw + 0.75) * 2 * kPi, 0, body.r);
    body.t[0] = body.t[1] = body.t[2] = 0;
    std::vector<Pose> world(m_joints.size());
    for (int j : m_order) {
        Pose local;
        rotation(frame->angles[3 * j], frame->angles[3 * j + 1], frame->angles[3 * j + 2], local.r);
        const float* t = m_joints[j].parent < 0 ? frame->root : m_joints[j].offset;
        std::copy(t, t + 3, local.t);
        world[j] = compose(m_joints[j].parent < 0 ? body : world[m_joints[j].parent], local);
    }

    // The options page's camera (GameOptions.cpp, preview_scene_setup): 10600
    // units away through a 512 lens. A figure is about 3020 units tall and gets
    // the same share of the picture whatever its shape.
    const float distance = 10600.0f;
    const int ss = 2;                                 // samples a pixel, each way
    const int w = width * ss, h = height * ss;
    const float lens = std::min(h * 0.86f / 3100.0f, w * 0.92f / 1300.0f) * distance;
    const float cx = w * 0.5f, floorY = h * 0.5f + 3100.0f * lens / distance * 0.5f;

    // Its three lights sit a little in front of the figure; the ambient is 1024
    // of 4096. Directions in camera space, towards the light.
    static const float kLights[3][3] = {{100, 80, -780}, {-100, 80, -780}, {-100, 0, -780}};
    float lights[3][3];
    for (int i = 0; i < 3; ++i) {
        const float len = std::sqrt(kLights[i][0] * kLights[i][0] + kLights[i][1] * kLights[i][1] +
                                    kLights[i][2] * kLights[i][2]);
        for (int k = 0; k < 3; ++k) lights[i][k] = kLights[i][k] / len;
    }

    std::vector<float> depth((size_t)w * h, 0.0f);    // 1 / z, larger is nearer
    std::vector<uint32_t> big((size_t)w * h, 0);
    for (const Triangle& t : m_triangles) {
        float sx[3], sy[3], iz[3], shade[3];
        for (int c = 0; c < 3; ++c) {
            float v[3], nn[3];
            world[t.joint].apply(t.p[c], v, true);
            world[t.joint].apply(t.n[c], nn, false);
            iz[c] = 1.0f / std::max(1.0f, distance - v[2]);
            sx[c] = cx - v[0] * lens * iz[c];
            sy[c] = floorY - v[1] * lens * iz[c];
            shade[c] = 63.0f / 255.0f;
            for (const auto& li : lights)
                shade[c] += std::max(0.0f, -nn[0] * li[0] + nn[1] * li[1] - nn[2] * li[2]);
            shade[c] = std::min(1.0f, shade[c]);
        }
        const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
        if (area <= 0) continue;                      // the game's back-face test
        const int x0 = std::max(0, (int)std::floor(std::min({sx[0], sx[1], sx[2]})));
        const int x1 = std::min(w - 1, (int)std::ceil(std::max({sx[0], sx[1], sx[2]})));
        const int y0 = std::max(0, (int)std::floor(std::min({sy[0], sy[1], sy[2]})));
        const int y1 = std::min(h - 1, (int)std::ceil(std::max({sy[0], sy[1], sy[2]})));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = x + 0.5f, py = y + 0.5f;
                const float a = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
                const float b = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
                const float c = 1.0f - a - b;
                if (a < 0 || b < 0 || c < 0) continue;
                const float z = a * iz[0] + b * iz[1] + c * iz[2];
                float& zb = depth[(size_t)y * w + x];
                if (z <= zb) continue;
                const float u = a * t.uv[0][0] + b * t.uv[1][0] + c * t.uv[2][0];
                const float v = a * t.uv[0][1] + b * t.uv[1][1] + c * t.uv[2][1];
                const int tx = std::max(0, std::min(m_skinW - 1, (int)(u * m_skinW)));
                const int ty = std::max(0, std::min(m_skinH - 1, (int)(v * m_skinH)));
                const uint8_t* s = &m_skin[((size_t)ty * m_skinW + tx) * 4];
                if (s[3] < 128) continue;
                zb = z;
                const float k = a * shade[0] + b * shade[1] + c * shade[2];
                big[(size_t)y * w + x] = 0xFF000000u | (uint32_t)(s[0] * k) << 16 |
                                         (uint32_t)(s[1] * k) << 8 | (uint32_t)(s[2] * k);
            }
    }

    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            uint32_t sum[4] = {0, 0, 0, 0};
            for (int k = 0; k < ss * ss; ++k) {
                const uint32_t c = big[(size_t)(y * ss + k / ss) * w + x * ss + k % ss];
                for (int i = 0; i < 4; ++i) sum[i] += (c >> (8 * i)) & 255;
            }
            uint32_t c = 0;
            for (int i = 0; i < 4; ++i) c |= (sum[i] / (ss * ss)) << (8 * i);
            (*out)[(size_t)y * width + x] = c;
        }
}

}  // namespace re1
