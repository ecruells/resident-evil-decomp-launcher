#pragma once
// A player model (.EMD, the PC layout): checking that the game can take one,
// and drawing it the way the game's OPTIONS > BONUS page does - the same
// skeleton, standing animation, camera, lights and shading, in software so that
// it needs no graphics API and looks the same everywhere.
//
// An .EMD ends in a 5-dword directory: [1] skeleton, [2] animations, [3] mesh
// (a TMD of 0x34000609 textured gouraud triangles, one object per joint plus
// the magazine a reload drops), [4] texture (an 8 bpp TIM, one CLUT row per 128-texel page; the
// Saturn conversions are taller and name their 256-line page in the packet).

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// What the game accepts (src/game/Outfits.cpp there checks the same). `why` is
// a phrase that follows the file's name: "is not a player model".
bool checkPlayerModel(const std::vector<uint8_t>& emd, std::string* why);

// Makes a player model out of any character's: the cutscene actors (EM102x) have
// animations of their own, and Barry's and Wesker's files lack the sixteenth
// mesh part. `emd` keeps its mesh, texture and joint positions and takes what is
// missing from `player`, the stock model of the character that will wear it. A
// model that is complete, or is no character at all, is left alone.
void completePlayerModel(std::vector<uint8_t>* emd, const std::vector<uint8_t>& player);

class PlayerModel {
public:
    bool load(const std::vector<uint8_t>& emd, std::string* why);
    bool loaded() const { return !m_triangles.empty(); }
    // An HD skin: the same picture at any size, RGBA.
    void setSkin(std::vector<uint8_t> rgba, int width, int height);

    struct View {
        double yaw = 0;       // turns, 0 = facing the camera
        int tick = 0;         // 1/30 s into the standing animation
    };
    // Draws the figure standing in a width x height picture, transparent around
    // it: `out` is premultiplied ARGB32, one uint32_t per pixel.
    void render(const View& view, int width, int height, std::vector<uint32_t>* out) const;

private:
    struct Triangle {
        int joint;
        float p[3][3], n[3][3], uv[3][2];
    };
    struct Joint {
        int parent = -1;
        float offset[3] = {0, 0, 0};
    };
    struct Frame {
        int ticks = 1;
        float root[3] = {0, 0, 0};
        std::vector<float> angles;   // 3 a joint, radians
    };
    std::vector<Triangle> m_triangles;
    std::vector<Joint> m_joints;     // parents come first
    std::vector<int> m_order;
    std::vector<Frame> m_standing;
    std::vector<uint8_t> m_skin;
    int m_skinW = 0, m_skinH = 0;
};

}  // namespace re1
