//
// Created by igor on 12/07/2026.
//

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <neutrino/neutrino.hh>

#include <ke/assets/sprites.hh>
#include <ke/assets/backdrop.hh>
#include <ke/scenes/play_game_scene.hh>
#include <ke/assets/registry.hh>
#include <ke/game/model.hh>
#include <ke/game/sfx.hh>

namespace {
    // The stacking order of the game's sprite categories, as bands drawn one after another.
    // Within a band things overlap by position: the band is sorted by y, stably, so sprites at
    // the same y keep the order they were added in. Between bands the order is fixed no matter
    // where anything is.
    enum band : std::size_t {
        playfield, // bricks and the paddle, interleaved by y
        enemies,
        balls,
        capsules,
        effects,   // sparks, dying enemies, the paddle's shield and death
        hud,
        band_count
    };

    // One sprite frame to draw: in which band, at what y within it, where, and which.
    struct ke_draw {
        float y;
        neutrino::point pos;
        neutrino::sprite_id sprite;
        std::size_t frame;
    };

    using ke_bands = std::array <std::vector <ke_draw>, band_count>;

    // A model position as a KE pixel. This is the one place gameplay positions leave the strong
    // vocabulary; KE runs at a logical 320x200, so a world position is a screen pixel.
    [[nodiscard]] neutrino::point to_pixel(neutrino::world_pos pos) {
        return {static_cast <int>(std::lround(pos.x)), static_cast <int>(std::lround(pos.y))};
    }

    void add(ke_bands& bands, band which, float y, neutrino::point pos, const rs::ke_sheet& sheet, std::size_t frame) {
        bands[which].push_back({y, pos, sheet.frames, frame});
    }

    void add(ke_bands& bands, band which, float y, neutrino::point pos, const neutrino::sprite_instance& anim) {
        bands[which].push_back({y, pos, anim.sprite(), anim.frame()});
    }

    void draw(ke_bands& bands) {
        for (std::vector <ke_draw>& in_band : bands) {
            std::stable_sort(in_band.begin(), in_band.end(),
                             [](const ke_draw& a, const ke_draw& b) { return a.y < b.y; });
            for (const ke_draw& d : in_band) {
                neutrino::draw_sprite(d.pos, d.sprite, d.frame);
            }
        }
    }

    // Fill the bands with the game's sprites, read from the model.
    void draw_bricks(ke_bands& bands) {
        const auto& assets = rs::require_ke_assets();
        if (!assets.bricks) {
            return;
        }
        // Alive and flung bricks both draw at their current pos (flung ones slide off-screen). A
        // brick whose tile the sheet lacks has no picture (nor a collider size, build_bricks).
        const std::size_t count = rs::frame_count(*assets.bricks);
        for (const brick& b : model::instance().get_level_info().bricks) {
            if (b.frame >= 0 && static_cast <std::size_t>(b.frame) < count) {
                add(bands, playfield, b.pos.y, to_pixel(b.pos), *assets.bricks, static_cast <std::size_t>(b.frame));
            }
        }
    }

    void draw_paddle(ke_bands& bands) {
        const auto& assets = rs::require_ke_assets();
        if (!assets.paddle) {
            return;
        }
        const paddle_info& p = model::instance().get_paddle();
        const auto& li = model::instance().get_level_info();
        const auto y = static_cast <float>(p.y);
        if (li.paddle_death_ticks >= 0) {
            const auto& anim = rs::paddle_death_anim;
            const int index = li.paddle_death_ticks / anim.ticks;
            if (index < anim.count) {
                const auto frame = anim.frames[index];
                const auto r = rs::frame_rect(*assets.paddle, frame);
                add(bands, effects, y, to_pixel({p.x + (p.w - r.w) * 0.5f, y}), *assets.paddle, frame);
            }
            return;
        }
        add(bands, playfield, y, neutrino::point{p.x, p.y}, *assets.paddle, rs::ke_paddle_frame(p.state, p.size));
        if (p.shield > 0) {
            const auto& anim = p.shield == 1 ? rs::hit_brick_anim : rs::hit_wall_anim;
            const auto frame = anim.frames[(li.animation_ticks / 3) % anim.count];
            const auto r = rs::frame_rect(*assets.balls, frame);
            add(bands, effects, y, to_pixel({p.x + 4.0f - r.w * 0.5f, p.y + p.h * 0.5f - r.h * 0.5f}),
                *assets.balls, frame);
        }
    }

    void draw_enemies(ke_bands& bands) {
        const auto& assets = rs::require_ke_assets();
        const auto& li = model::instance().get_level_info();
        if (li.hatch_ticks >= 0) {
            const auto frame = rs::enemy_hatch_anim.frames[li.hatch_ticks / rs::enemy_hatch_anim.ticks];
            add(bands, enemies, 16.0f, neutrino::point{144, 16}, *assets.enemies, frame);
        }
        for (const auto& enemy : li.enemies) {
            add(bands, enemy.alive ? enemies : effects, enemy.pos.y, to_pixel(enemy.pos),
                *assets.enemies, enemy.frame());
        }
    }

    void draw_number(ke_bands& bands, long value, int x, int digits) {
        const auto& sheet = *rs::require_ke_assets().digits;
        for (int i = digits - 1; i >= 0; --i) {
            add(bands, hud, 0.0f, neutrino::point{x + i * 8, 4}, sheet, static_cast <std::size_t>(value % 10));
            value /= 10;
        }
    }

    void draw_game_over() {
        neutrino::draw_rect_fill(neutrino::rect{52, 80, 216, 40}, neutrino::color{0, 0, 0, 255});
        const neutrino::font_id font = rs::require_ke_assets().font.value();
        const neutrino::text_params params{.color = {255, 235, 120, 255}, .align = neutrino::text_align::center};
        neutrino::draw_text(neutrino::point{160, 86}, "GAME OVER", font, params); // centred on the 320 screen
        neutrino::draw_text(neutrino::point{160, 104}, "CLICK TO RESTART", font, params);
    }

    void draw_balls(ke_bands& bands) {
        const auto& assets = rs::require_ke_assets();
        if (!assets.balls) {
            return;
        }
        for (const ball_state& ball : model::instance().get_level_info().balls) {
            if (!ball.active) {
                continue;
            }
            // ball.pos is the collider CENTRE; the sprite pivots top-left, so shift by half the
            // frame to centre the graphic on the body.
            const std::size_t frame = rs::ke_ball_frame(ball.kind, ball.size);
            const neutrino::rect fr = rs::frame_rect(*assets.balls, frame);
            const neutrino::world_delta to_top_left{
                -static_cast <float>(fr.w) * 0.5f, -static_cast <float>(fr.h) * 0.5f
            };
            add(bands, balls, ball.pos.y, to_pixel(ball.pos + to_top_left), *assets.balls, frame);
        }
    }

    void draw_effects(ke_bands& bands) {
        for (const hit_effect& fx : model::instance().get_level_info().effects) {
            add(bands, effects, fx.pos.y, to_pixel(fx.pos), fx.anim);
        }
    }

    void draw_capsules(ke_bands& bands) {
        for (const capsule& c : model::instance().get_level_info().capsules) {
            add(bands, capsules, c.pos.y, to_pixel(c.pos), c.anim);
        }
    }
}

void play_game_scene::on_enter() {
    model::instance().load_level();
    m_mechanics.load(model::instance()); // builds the physical world from the domain
    ke::audio::instance().load(*m_assets.m_resources); // load KE_MAIN.DIG SFX

    m_backdrop_level.reset(); // render() draws the backdrop of the level now loaded
    m_ready = true;
}

void play_game_scene::on_exit() {
    // Only what this scene owns. The assets stay published: they belong to the application and
    // outlive every scene, so re-entering gameplay does not have to re-publish them.
    model::instance().get_level_info().clear();
}

void play_game_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (!m_ready) {
        return;
    }
    auto& m = model::instance();
    if (m.get_lives() <= 0 && m.get_level_info().paddle_death_ticks >= 24
        && in.mouse(neutrino::mouse_button::left).pressed) {
        m.restart_game();
        m_mechanics.load(m);
    }
    // Poll the frame's render-space pointer (no event gating, no manual coord conversion) and hand
    // it to the domain as the paddle-centre target; physics resolves it against the walls. dt is a
    // constant seconds tick -- no ms/1000 conversion any more.
    //
    // Only when the pointer is actually over the window: off-screen the reported position is not
    // meaningful, and steering from it would drag the paddle to the left wall before the player has
    // touched the mouse. The paddle simply holds its last target instead.
    if (in.pointer().on_screen) {
        model::instance().set_paddle_target(static_cast <int>(in.pointer().render.x));
    }
    m_mechanics.tick(model::instance(), dt);
}

void play_game_scene::render() {
    if (!m_ready) {
        return;
    }
    // 1. The backdrop: kept between frames, drawn again for a new level, and in full when the
    //    layer lost what it held (its first frame, a device reset).
    const int level = model::instance().get_level();
    if (neutrino::needs_redraw(m_backdrop) || m_backdrop_level != level) {
        WITH_LAYER(m_backdrop) {
            rs::draw_backdrop(*m_assets.board, *m_assets.fill, rs::ke_fill_block_for_level(level));
        }
        m_backdrop_level = level;
    }

    // 2. The game's sprites, band by band. KE runs at a logical 320x200, so world positions are
    //    already screen pixels -- no camera.
    WITH_LAYER(m_play) {
        ke_bands bands;
        draw_bricks(bands);
        draw_enemies(bands);
        draw_paddle(bands);
        draw_balls(bands);
        draw_effects(bands);
        draw_capsules(bands);
        draw_number(bands, model::instance().get_score(), 56, 6);
        draw_number(bands, std::max(0, model::instance().get_lives()), 153, 2);
        draw(bands);
        if (model::instance().get_lives() <= 0 && model::instance().get_level_info().paddle_death_ticks >= 24) {
            draw_game_over();
        }
    }
}
