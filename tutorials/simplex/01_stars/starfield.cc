//
// Created by igor on 23/10/2026.
//

#include <cmath>
#include <vector>

#include <neutrino/simplex/entry_point.hh>
#include <neutrino/simplex/application.hh>
#include <neutrino/random.hh>
#include <euler/vector/vector.hh>

using namespace neutrino;

namespace {
    struct star {
        euler::vec3 <float> pos;
        float speed_scale = 1.0f;
    };

    class starfield : public simplex::application {
        public:
            starfield()
                : m_stars(250) {
            }

            bool on_create() override {
                for (auto& s : m_stars) {
                    reinit_star(s, true);
                }
                return true;
            }

            bool on_update(float dt, const input_snapshot& input) override {
                if (input.key(neutrino::key::escape).pressed) {
                    return false;
                }

                const auto [w, h] = canvas_size();
                // The screen persists between frames: clear it, or the stars leave trails.
                clear();
                const auto center_x = static_cast <float>(w) / 2.0f;
                const auto center_y = static_cast <float>(h) / 2.0f;
                constexpr float focal_length = 400.0f;
                // update position
                for (auto& s : m_stars) {
                    s.pos.z() -= 20.0f*s.speed_scale*dt;
                }
                // draw
                for (auto& s : m_stars) {
                    if (std::abs(s.pos.z()) < 1) {
                        reinit_star(s, false);
                    } else {
                        // Perspective divide: screen = center + (world * focal) / z
                        const float inv_z = focal_length / s.pos.z();
                        const float x = center_x + s.pos.x() * inv_z;
                        const float y = center_y + s.pos.y() * inv_z;
                        if (x <= 0 || x >= static_cast <float>(w) || y <= 0 || y >= static_cast <float>(h)) {
                            reinit_star(s, false);
                        } else {
                            draw_point(static_cast <int>(x), static_cast <int>(y), colors::red);
                        }
                    }
                }
                return true;
            }

            void on_destroy() override {
            }

        private:
            // A star somewhere in front of the camera, around the line of sight. At the start it
            // can be at any depth; one that flew past or off the screen comes back at the far end.
            void reinit_star(star& s, bool random_z) const {
                const auto [w, h] = canvas_size();
                const float half_w = static_cast <float>(w) / 2.0f;
                const float half_h = static_cast <float>(h) / 2.0f;
                const float rx = random::between(-half_w, half_w);
                const float ry = random::between(-half_h, half_h);
                const float rz = random_z ? random::between(100.0f, 1000.0f) : 1000.0f;

                s.pos = {rx, ry, rz};
                s.speed_scale = random::between(0.8f, 1.2f);
            }

        private:
            std::vector <star> m_stars;
    };
}

SIMPLEX_MAIN(starfield, 640, 480, "Stars...", 1.0);
