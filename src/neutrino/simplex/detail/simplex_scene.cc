//
// Created by igor on 04/11/2026.
//

#include "simplex/detail/simplex_scene.hh"
#include "simplex/detail/application_adapter.hh"

namespace neutrino::simplex::detail {
    simplex_scene::simplex_scene(application_adapter& adapter)
        : m_adapter(adapter) {
    }

    void simplex_scene::on_enter() {
        m_adapter.scene_entered(this);
    }

    void simplex_scene::on_exit() {
        m_adapter.scene_exited();
    }

    void simplex_scene::fixed_update(sim_duration, const input_snapshot&) {
        // The program's on_update runs once per frame, from the adapter's frame hook.
    }

    void simplex_scene::render() {
        m_adapter.present();
    }
}
