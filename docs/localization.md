# Localization, bidirectional text, shaping, and IME

b2d includes translation tables with CLDR plural rules, Arabic contextual shaping, bidirectional reordering, grapheme-cluster-safe wrapping, and OS input method editor composition.

## Translation tables and CLDR plural rules

```blood
let tr = b2d.Translations.new("en-US")
tr.load_text("en", "play = Play\ncoins.one = {n} coin\ncoins.other = {n} coins\n")
tr.set("nb", "play", "Spill")
tr.use_game_locale(g)
let label = tr.t("play")
let line = tr.t_plural("coins", 3)
let _ = (label.len(), line.len())
```

- `Translations.t(key)` checks the full active locale, then the primary language code, then the fallback locale, and finally returns `key`.
- `plural_form(locale, n)` implements CLDR cardinal rules for English, Nordic and Western European languages, French, Slavic languages, Arabic, and East Asian languages.
- `t_args(key, args)` replaces `{0}`, `{1}`, and subsequent placeholders.

## Right-to-left layout, shaping, and grapheme clusters

```blood
let rtl = b2d.is_rtl_locale(g.locale())
let align = b2d.rtl_align(.Left, rtl)
g.text_in_shaped("Hello world", 20.0, 20.0, 300.0, align, if rtl { .Rtl } else { .Ltr })
```

- `shape_arabic(s)` maps Arabic letters to contextual presentation forms and mandatory Lam-Alef ligatures.
- `reorder_bidi_visual(s, dir)` orders mixed RTL and LTR runs visually while preserving embedded numbers and mirroring paired brackets.
- `grapheme_clusters(s)` keeps combining diacritics, Indic conjuncts, variation selectors, skin-tone modifiers, and ZWJ emoji intact across line breaks.
- `rtl_align` and `rtl_x` mirror horizontal alignments and UI coordinates for RTL locales.

## Input method editors (IME)

When text input is active on desktop or in browsers, b2d delivers live pre-edit composition updates:

- `g.ime_active()` reports whether the OS input method editor is composing text.
- `g.ime_text()`, `g.ime_cursor()`, and `g.ime_selection()` return the active pre-edit string and caret span.
- `g.set_ime_rect(x, y, w, h)` positions the OS candidate popup next to your text field.
