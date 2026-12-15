//
// Created by igor on 15/12/2026.
//

#include <neutrino/video/painter/mesh_effects.hh>
#include <failsafe/enforce.hh>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace neutrino {
    namespace {
        constexpr double tau = 2.0 * std::numbers::pi;

        [[nodiscard]] float radians(float degrees) noexcept {
            return degrees * (std::numbers::pi_v <float> / 180.0f);
        }

        // @p value + @p speed × @p seconds, kept within 0..@p period (@p period itself
        // excluded), so a value advanced for hours keeps its precision. In double, so a large
        // step does not overflow.
        [[nodiscard]] float advanced(float value, float speed, float seconds, float period) {
            const auto turn = static_cast <double>(period);
            const double next = std::fmod(static_cast <double>(value) + static_cast <double>(speed) * static_cast <double>(seconds),
                                          turn);
            const auto wrapped = static_cast <float>(next < 0.0 ? next + turn : next);
            return wrapped < period ? wrapped : 0.0f; // a step just below 0, or just below a turn, rounds up to it
        }

        void check_step(const char* message, float speed, float seconds) {
            ENFORCE(std::isfinite(speed) && std::isfinite(seconds), message, speed, seconds);
        }

        // The wave's offset at @p place: @p amplitude × sin(2π(@p frequency × @p place + @p phase)).
        // The angle is worked out in double, so a large frequency does not overflow it.
        [[nodiscard]] float wave_at(float amplitude, float frequency, float phase, float place) noexcept {
            const double angle = tau * (static_cast <double>(frequency) * static_cast <double>(place)
                                        + static_cast <double>(phase));
            return amplitude * static_cast <float>(std::sin(angle));
        }

        // Where @p a is on @p box, in render pixels.
        [[nodiscard]] render_pos on_box(const anchor& a, const render_rect& box) noexcept {
            if (a.units() == anchor::unit::pixel) {
                return {box.x + a.x(), box.y + a.y()};
            }
            return {box.x + a.x() * box.w, box.y + a.y() * box.h};
        }

        [[nodiscard]] bool finite(const anchor& a) noexcept {
            return std::isfinite(a.x()) && std::isfinite(a.y());
        }

        void check_wave(const char* message, float amplitude, float frequency, float phase) {
            ENFORCE(std::isfinite(amplitude) && std::isfinite(frequency) && std::isfinite(phase), message);
        }

        void check_skew(const char* message, float angle) {
            ENFORCE(std::isfinite(angle) && angle > -90.0f && angle < 90.0f, message, angle);
        }

        [[nodiscard]] render_pos middle(const render_rect& box) noexcept {
            return {box.x + box.w * 0.5f, box.y + box.h * 0.5f};
        }

        [[nodiscard]] std::uint8_t darkened(std::uint8_t c, float by) noexcept {
            return static_cast <std::uint8_t>(std::lround(static_cast <float>(c) * by));
        }
    }

    void wave_horizontal::advance(std::chrono::duration <float> dt) {
        check_step("wave_horizontal::advance: the speed and the step must be finite, not", speed, dt.count());
        phase = advanced(phase, speed, dt.count(), 1.0f);
    }

    void wave_horizontal::operator()(mesh_grid& grid) const {
        check_wave("wave_horizontal: amplitude, frequency and phase must be finite", amplitude, frequency, phase);
        for (int row = 0; row <= grid.rows(); ++row) {
            const float offset = wave_at(amplitude, frequency, phase, grid.place(0, row).v);
            for (int col = 0; col <= grid.cols(); ++col) {
                grid.at(col, row).position.x += offset;
            }
        }
    }

    void wave_vertical::advance(std::chrono::duration <float> dt) {
        check_step("wave_vertical::advance: the speed and the step must be finite, not", speed, dt.count());
        phase = advanced(phase, speed, dt.count(), 1.0f);
    }

    void wave_vertical::operator()(mesh_grid& grid) const {
        check_wave("wave_vertical: amplitude, frequency and phase must be finite", amplitude, frequency, phase);
        for (int col = 0; col <= grid.cols(); ++col) {
            const float offset = wave_at(amplitude, frequency, phase, grid.place(col, 0).u);
            for (int row = 0; row <= grid.rows(); ++row) {
                grid.at(col, row).position.y += offset;
            }
        }
    }

    void skew_horizontal::operator()(mesh_grid& grid) const {
        check_skew("skew_horizontal: the angle must be between -90 and 90 degrees, not", angle);
        const float slope = std::tan(radians(angle));
        const float mid_y = middle(grid.bounds()).y;
        for (vertex& v : grid.corners()) {
            v.position.x -= (v.position.y - mid_y) * slope;
        }
    }

    void skew_vertical::operator()(mesh_grid& grid) const {
        check_skew("skew_vertical: the angle must be between -90 and 90 degrees, not", angle);
        const float slope = std::tan(radians(angle));
        const float mid_x = middle(grid.bounds()).x;
        for (vertex& v : grid.corners()) {
            v.position.y += (v.position.x - mid_x) * slope;
        }
    }

    void perspective::operator()(mesh_grid& grid) const {
        ENFORCE(std::isfinite(top) && std::isfinite(bottom), "perspective: top and bottom must be finite");
        for (int row = 0; row <= grid.rows(); ++row) {
            const float v = grid.place(0, row).v;
            const float taper = top + (bottom - top) * v;
            const float mid_x = (grid.at(0, row).position.x + grid.at(grid.cols(), row).position.x) * 0.5f;
            for (int col = 0; col <= grid.cols(); ++col) {
                float& x = grid.at(col, row).position.x;
                x = mid_x + (x - mid_x) * taper;
            }
        }
    }

    void pinch_punch::operator()(mesh_grid& grid) const {
        ENFORCE(finite(centre) && std::isfinite(radius) && std::isfinite(amount) && radius >= 0.0f,
                "pinch_punch: the centre, radius and amount must be finite and the radius not negative");
        const render_rect box = grid.bounds();
        if (radius == 0.0f || !(box.w > 0.0f) || !(box.h > 0.0f)) {
            return; // nothing within reach, or no box to measure on
        }
        const render_pos c = on_box(centre, box);
        for (vertex& v : grid.corners()) {
            const float dx = (v.position.x - c.x) / box.w;
            const float dy = (v.position.y - c.y) / box.h;
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (distance >= radius) {
                continue;
            }
            const float reach = 1.0f - distance / radius;
            const float factor = 1.0f + amount * reach * reach;
            v.position = {c.x + (v.position.x - c.x) * factor, c.y + (v.position.y - c.y) * factor};
        }
    }

    void rotate_3d::advance(std::chrono::duration <float> dt) {
        const float s = dt.count();
        ENFORCE(std::isfinite(pitch_speed) && std::isfinite(yaw_speed) && std::isfinite(roll_speed) && std::isfinite(s),
                "rotate_3d::advance: the speeds and the step must be finite, not", pitch_speed, yaw_speed, roll_speed, s);
        pitch = advanced(pitch, pitch_speed, s, 360.0f);
        yaw = advanced(yaw, yaw_speed, s, 360.0f);
        roll = advanced(roll, roll_speed, s, 360.0f);
    }

    void rotate_3d::operator()(mesh_grid& grid) const {
        ENFORCE(std::isfinite(pitch) && std::isfinite(yaw) && std::isfinite(roll) && finite(pivot),
                "rotate_3d: the angles and the pivot must be finite");
        ENFORCE(std::isfinite(perspective) && perspective >= 0.0f, "rotate_3d: perspective must be finite and not negative,",
                "not", perspective);
        ENFORCE(shade >= 0.0f && shade <= 1.0f, "rotate_3d: shade must be within 0..1, not", shade);

        const render_rect box = grid.bounds();
        const render_pos p = on_box(pivot, box);
        const float larger = std::max(box.w, box.h);
        // 0: no perspective. In double, as the projection below: a large perspective does not
        // overflow, and a tiny one keeps a nearest distance above 0.
        const double eye = static_cast <double>(perspective) * static_cast <double>(larger);
        const float half = larger * 0.5f;
        const float cr = std::cos(radians(roll));
        const float sr = std::sin(radians(roll));
        const float cy = std::cos(radians(yaw));
        const float sy = std::sin(radians(yaw));
        const float cp = std::cos(radians(pitch));
        const float sp = std::sin(radians(pitch));
        for (vertex& v : grid.corners()) {
            // x right, y down, z away from the eye.
            const float x0 = v.position.x - p.x;
            const float y0 = v.position.y - p.y;
            // roll, in the plane: clockwise on screen
            const float x1 = x0 * cr - y0 * sr;
            const float y1 = x0 * sr + y0 * cr;
            // yaw, about the vertical axis: the right side goes away
            const float x2 = x1 * cy;
            const float z2 = x1 * sy;
            // pitch, about the horizontal axis: the top goes away
            const float y3 = y1 * cp + z2 * sp;
            const float z3 = -y1 * sp + z2 * cp;

            float scale = 1.0f;
            if (eye > 0.0) {
                // Nothing comes nearer than a hundredth of the eye's distance (it would blow up):
                // at most 100 times as large.
                scale = static_cast <float>(eye / std::max(eye + static_cast <double>(z3), eye * 0.01));
            }
            v.position = {p.x + x2 * scale, p.y + y3 * scale};
            if (shade > 0.0f && half > 0.0f) {
                const float by = 1.0f - shade * std::clamp(z3 / half, 0.0f, 1.0f);
                v.color = color{darkened(v.color.r, by), darkened(v.color.g, by), darkened(v.color.b, by), v.color.a};
            }
        }
    }
}
