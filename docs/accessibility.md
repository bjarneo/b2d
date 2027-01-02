# Accessibility guide

This document reviews accessibility across menus, controls, text sizes, colour palettes, captions, and motion effects in b2d.

## Menus and focus navigation

Every built-in menu widget supports mouse, keyboard, gamepad, and touch input without extra code.

- Keyboard arrows, Tab, Enter, and Escape move focus and activate controls.
- Gamepad D-pad, left stick, A, and B mirror keyboard navigation.
- Focus rings track the active widget and stay visible in high-contrast mode.
- Multi-line text areas and single-line text fields open an automatic gamepad on-screen keyboard when a controller is active.

## Text sizes and legibility

Use `g.readable()` as the minimum font height on every screen and headset.

- Call `g.apply_accessibility(settings)` with `Accessibility.text_scale` between `0.8` and `2.0`.
- Enable `Accessibility.high_contrast = true` to switch menus to black backgrounds, pure white text, gold accents, and cyan focus rings.
- Keep HUD elements inside `g.safe_area()` on phones and tablets.

## Controls and motor accessibility

- Let players rebind every action through `b2d.Actions` and `g.keys_page`.
- Respect `Accessibility.hold_to_toggle` so players can toggle sprint, aim, or crouch instead of holding a button.
- Provide touch controls with `g.touch_pad` on phones and tablets, and show control prompts matching `g.has_touch()` or `g.has_pad(0)`.

## Motion, comfort, and captions

- Scale camera shake by `accessibility.effective_shake()`, which returns `0.0` when `reduce_motion` is true.
- Skip or shorten `ScreenTransition` animations when `reduce_motion` is true.
- In VR, enable `VrLocomotion` snap turning and `draw_comfort_vignette` to limit motion sickness.
- Use `CaptionQueue` to render high-contrast timed captions for dialogue and key sound effects when `Accessibility.captions` is true.
- Use `accessible_color(c, accessibility.color_blind)` and distinct shapes or icons so gameplay never relies on red-green colour alone.
