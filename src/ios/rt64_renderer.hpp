#pragma once

#include <cstdint>
#include <memory>

#include "ultramodern/renderer_context.hpp"

namespace marioparty::renderer {
std::unique_ptr<ultramodern::renderer::RendererContext> create_rt64_context(
    uint8_t* rdram,
    ultramodern::renderer::WindowHandle window_handle,
    bool developer_mode);

uint64_t display_list_count();
}
