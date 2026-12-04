#include "ui/canvas_view.h"

#include <oui/painter.h>
#include <oui/theme.h>

#include <cmath>

using namespace olagarro;

namespace oui_paint
{

CanvasView::CanvasView(OpenDocument& document) : m_document{document}
{
}

void CanvasView::on_changed(std::function<void()> changed)
{
    m_changed = std::move(changed);
}

void CanvasView::on_tool(std::function<void(const ToolEvent&)> tool)
{
    m_tool = std::move(tool);
}

void CanvasView::on_pointer(std::function<oui::Pointer(bool held, std::optional<Position> in_view)> pointer)
{
    m_pointer_for_tool = std::move(pointer);
}

void CanvasView::on_overlay(std::function<void(std::uint32_t* pixels, int width, int height)> overlay)
{
    m_overlay = std::move(overlay);
}

void CanvasView::on_keys(std::function<bool(const oui::Event&)> keys)
{
    m_keys = std::move(keys);
}

bool CanvasView::claims_key(const oui::Event& key) const
{
    return m_claiming_keys && (std::holds_alternative<oui::KeyEvent>(key) || std::holds_alternative<oui::TextEvent>(key));
}

void CanvasView::changed()
{
    if(m_changed)
    {
        m_changed();
    }
}

Position CanvasView::middle() const
{
    const auto& viewport{m_document.viewport()};
    return {viewport.view_width() / 2.0, viewport.view_height() / 2.0};
}

void CanvasView::zoom_in()
{
    m_document.viewport().zoom_in(middle());
    changed();
}

void CanvasView::zoom_out()
{
    m_document.viewport().zoom_out(middle());
    changed();
}

void CanvasView::start_at(double zoom, Position centre)
{
    m_start = std::pair{zoom, centre};
}

void CanvasView::zoom_to_fit()
{
    m_document.viewport().zoom_to_fit();
    changed();
}

void CanvasView::zoom_to(int x, int y, int width, int height)
{
    m_document.viewport().zoom_to(x, y, width, height);
    changed();
}

void CanvasView::actual_size()
{
    m_document.viewport().set_zoom(1.0, middle());
    changed();
}

oui::Size CanvasView::measure(const oui::Constraints& constraints) const
{
    return {constraints.max_width, constraints.max_height};
}

void CanvasView::paint(oui::Painter& painter, const oui::Theme&) const
{
    m_pixels = painter.pixel_bounds(m_bounds);
    if(!m_pixels || m_pixels->width <= 0 || m_pixels->height <= 0)
    {
        return;
    }
    const auto width{oui::whole(m_pixels->width)};
    const auto height{oui::whole(m_pixels->height)};
    auto& viewport{m_document.viewport()};
    viewport.set_view_size(width, height);
    if(!m_fitted)
    {
        // A document opens as big as fits, never above actual size, unless told where to start.
        if(m_start)
        {
            viewport.look_at(m_start->first, m_start->second);
        }
        else
        {
            viewport.zoom_to_fit();
        }
        m_fitted = true;
    }
    const auto size{static_cast<std::size_t>(width) * static_cast<std::size_t>(height)};
    const auto& document{m_document.document()};
    auto& display{m_document.display()};
    const Drawn now{display.generation(), viewport.origin(), viewport.zoom(), width, height, document.width(),
                    document.height()};
    if(!m_drawn || m_drawn->generation != now.generation || m_drawn->origin.x != now.origin.x ||
       m_drawn->origin.y != now.origin.y || m_drawn->zoom != now.zoom || m_drawn->width != now.width ||
       m_drawn->height != now.height || m_drawn->image_width != now.image_width ||
       m_drawn->image_height != now.image_height)
    {
        m_view.resize(size);
        render_view(viewport, display, document.width(), document.height(), m_view.data(), width, height, 0x808080u);
        m_drawn = now;
    }
    m_buffer.assign(m_view.begin(), m_view.end());
    // The edge worked out again only when the selection or the view changed: the ants moving only recolour it.
    const auto& mask{document.selection().mask()};
    const auto same_mask{mask.has_value() == m_edge.mask.has_value() && (!mask || mask->tiles() == m_edge.mask->tiles())};
    if(!same_mask || m_edge.origin.x != viewport.origin().x || m_edge.origin.y != viewport.origin().y ||
       m_edge.zoom != viewport.zoom() || m_edge.width != width || m_edge.height != height)
    {
        m_edge = {mask, viewport.origin(), viewport.zoom(), width, height,
                  selection_edge(viewport, document.selection(), width, height)};
    }
    draw_marching_ants(m_edge.pixels, m_buffer.data(), width, height, m_ants_phase);
    if(m_overlay)
    {
        m_overlay(m_buffer.data(), width, height);
    }
    painter.draw_image(m_bounds, {m_buffer.data(), width, height, width}, {});
}

std::optional<Position> CanvasView::in_view(const oui::MouseEvent& mouse) const
{
    if(!mouse.pixel || !m_pixels)
    {
        return std::nullopt;
    }
    return Position{static_cast<double>(mouse.pixel->x - m_pixels->x) + 0.5,
                    static_cast<double>(mouse.pixel->y - m_pixels->y) + 0.5};
}

bool CanvasView::handle_event(const oui::Event& event)
{
    auto& viewport{m_document.viewport()};
    if(m_claiming_keys && m_keys &&
       (std::holds_alternative<oui::KeyEvent>(event) || std::holds_alternative<oui::TextEvent>(event)) && m_keys(event))
    {
        return true;
    }
    if(const auto* const key{std::get_if<oui::KeyEvent>(&event)}; key != nullptr && !key->control && !key->alt)
    {
        // Page Up and Page Down scroll a view's height, less a little to keep one's place; Home and End go to the
        // top left and the bottom right corners.
        const auto page{viewport.view_height() * 0.9};
        constexpr auto far{1e9};
        switch(key->key)
        {
        case oui::Key::page_up:
            viewport.scroll_by(0.0, page);
            break;
        case oui::Key::page_down:
            viewport.scroll_by(0.0, -page);
            break;
        case oui::Key::home:
            viewport.scroll_by(far, far);
            break;
        case oui::Key::end:
            viewport.scroll_by(-far, -far);
            break;
        default:
            return false;
        }
        changed();
        return true;
    }
    const auto* const mouse{std::get_if<oui::MouseEvent>(&event)};
    if(mouse == nullptr)
    {
        return false;
    }
    const auto at{in_view(*mouse)};
    m_in_view = at;
    if(mouse->wheel_delta != 0)
    {
        if(mouse->control && at)
        {
            if(mouse->wheel_delta > 0)
            {
                viewport.zoom_in(*at);
            }
            else
            {
                viewport.zoom_out(*at);
            }
        }
        else
        {
            // Three notches of the wheel go a tenth of the view.
            const auto step{std::max(16.0, viewport.view_height() / 30.0) * mouse->wheel_delta};
            if(mouse->shift)
            {
                viewport.scroll_by(step, 0.0);
            }
            else
            {
                viewport.scroll_by(0.0, step);
            }
        }
        changed();
        return true;
    }
    if(mouse->middle && mouse->pressed && mouse->pixel)
    {
        m_panning_from = *mouse->pixel;
        m_panning_with_key = false;
        return true;
    }
    // Space held as the left button goes down pans too, as in Paint.NET, until the button comes up.
    if(mouse->pressed && !mouse->middle && !mouse->right && !m_tool_button && mouse->pixel && m_pan_key && m_pan_key())
    {
        m_panning_from = *mouse->pixel;
        m_panning_with_key = true;
        return true;
    }
    if((mouse->middle || m_panning_with_key) && mouse->released && m_panning_from)
    {
        m_panning_from.reset();
        m_panning_with_key = false;
        return true;
    }
    if((mouse->middle_dragging || (m_panning_with_key && mouse->dragging)) && m_panning_from && mouse->pixel)
    {
        viewport.scroll_by(mouse->pixel->x - m_panning_from->x, mouse->pixel->y - m_panning_from->y);
        m_panning_from = *mouse->pixel;
        changed();
        return true;
    }
    if(at && m_tool && !mouse->middle)
    {
        ToolEvent tool;
        tool.at = viewport.image_at(*at);
        tool.in_view = *at;
        tool.shift = mouse->shift;
        tool.control = mouse->control;
        tool.alt = mouse->alt;
        if(mouse->pressed && !m_tool_button)
        {
            m_tool_button = mouse->right;
            tool.phase = ToolEvent::Phase::press;
            tool.secondary = mouse->right;
            m_tool(tool);
        }
        else if(m_tool_button && (mouse->dragging || mouse->right_dragging))
        {
            tool.phase = ToolEvent::Phase::move;
            tool.secondary = *m_tool_button;
            m_tool(tool);
        }
        else if(m_tool_button && mouse->released && mouse->right == *m_tool_button)
        {
            tool.phase = ToolEvent::Phase::release;
            tool.secondary = *m_tool_button;
            m_tool_button.reset();
            m_tool(tool);
        }
        else if(!m_tool_button && mouse->hover)
        {
            tool.phase = ToolEvent::Phase::hover;
            m_tool(tool);
        }
    }
    if(at)
    {
        const auto image{viewport.image_at(*at)};
        const auto& document{m_document.document()};
        if(image.x >= 0.0 && image.y >= 0.0 && image.x < document.width() && image.y < document.height())
        {
            m_pointer = Position{std::floor(image.x), std::floor(image.y)};
        }
        else
        {
            m_pointer.reset();
        }
        changed();
    }
    return mouse->hover || mouse->dragging || mouse->pressed || mouse->released;
}

bool CanvasView::takes_raw_pointer() const
{
    return true;
}

oui::Pointer CanvasView::pointer_at(oui::Point) const
{
    if(m_panning_from)
    {
        return oui::Pointer::grabbing;
    }
    if(m_pan_key && m_pan_key())
    {
        return oui::Pointer::hand;
    }
    return m_pointer_for_tool ? m_pointer_for_tool(m_tool_button.has_value(), m_in_view) : oui::Pointer::crosshair;
}

bool CanvasView::is_focusable() const
{
    return true;
}

} // namespace oui_paint
