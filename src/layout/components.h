// Muse components — the reusable fragment library (the "components/" dir).
//
// Each function returns a NodeBuilder fragment meant to be dropped into a page
// via .add() or referenced by the registry. On-brand tokens only: colors are
// palette values, spacing is the Space scale, never bare numbers.
#ifndef MUSE_COMPONENTS_H
#define MUSE_COMPONENTS_H

#include "builder.h"

namespace muse {

// --- design-tiny palette helpers (kept local; the real product has ds/tokens) ---
inline Color rgb(uint8_t r, uint8_t g, uint8_t b) { return {r, g, b, 255}; }
inline Color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) { return {r, g, b, a}; }
constexpr Color kBg      = {5, 7, 15, 255};     // #05070f
constexpr Color kInk     = {232, 236, 255, 255};// #e8ecff
constexpr Color kMuted   = {232, 236, 255, 140};// ink @ 55%
constexpr Color kFaint   = {232, 236, 255, 72}; // ink @ 28%
constexpr Color kAccent  = {91, 140, 255, 255}; // #5b8cff
constexpr Color kAccent2 = {91, 140, 255, 40};  // accent glow
constexpr Color kTeal    = {80, 200, 180, 255};
constexpr Color kViolet  = {120, 100, 200, 255};
constexpr Color kLine    = {255, 255, 255, 24}; // white @ ~9%

// --- Site nav bar: wordmark + links + primary CTA ---
inline NodeBuilder SiteNav() {
    return Row("nav")
        .fill(kBg).padding(Space::Within)
        .w(1100).gap(Space::Between)
        .cls("site-nav")
        .add(Label("nav-brand", "Muse")
            .size(18).text_color(kInk).font("'Inter',sans-serif"))
        .add(Row("nav-links").gap(Space::GroupPad)
            .add(Body("nav-features", "Features").text_color(kMuted).href("/#features"))
            .add(Body("nav-builder", "Builder").text_color(kMuted).href("/builder"))
            .add(Body("nav-store", "Store").text_color(kMuted).href("/")))
        .add(Row("nav-cta").gap(Space::Inline)
            .add(Body("nav-login", "Sign in").text_color(kMuted).href("/#"))
            .add(Rounded("nav-get")
                .fill(kAccent).radius(999).padding(Space::Inline).cls("mu-btn-primary")
                .add(Body("nav-get-t", "Start building").text_color(kInk).size(14))));
}

// --- Animated breath circle — the product's signature demo. ---
inline NodeBuilder BreathCircle(float size = 220, const char* cls = "breath") {
    return Rounded("breath")
        .box(-size/2, -size/2, size, size) // centered by parent; flow ignores x/y
        .fill(kAccent).radius(size/2).cls(cls);
}

// --- A feature card: icon swatch + heading + body ---
inline NodeBuilder FeatureCard(std::string id, const char* swatch,
                               Color icon, const char* title, const char* body) {
    return VStack(std::move(id)).gap(Space::Within)
        .padding(Space::Within).radius(18)
        .border(1, kLine).w(300).cls("feature-card")
        .add(Rounded("sw-" + std::string(swatch))
            .fill(rgba(icon.r,icon.g,icon.b,24)).radius(12).w(44).h(44)
            .cls("feature-icon"))
        .add(Heading("h-" + NodeId(std::string(title)).v, title).size(19).text_color(kInk))
        .add(Body("b-" + NodeId(std::string(body)).v, body).text_color(kMuted).size(14));
}

// --- Generic CTA button fragment (used by hero + CTA band) ---
inline NodeBuilder CtaBtn(std::string id, const char* label, const char* href,
                           bool primary = true) {
    return Rounded(std::move(id))
        .fill(primary ? kAccent : rgba(255,255,255,6))
        .radius(999).padding(Space::Inline).href(href)
        .cls(primary ? "mu-btn-primary" : "mu-btn")
        .add(Body("t-" + id, label).text_color(kInk).size(15));
}

// --- Footer ---
inline NodeBuilder SiteFooter() {
    return VStack("footer").gap(Space::GroupPad).padding(Space::Page)
        .fill(kBg).cls("site-footer")
        .add(Row("f-top").gap(Space::Between).w(1100)
            .add(VStack("f-brand").gap(Space::Inline)
                .add(Label("f-wordmark", "Muse").size(18).text_color(kInk))
                .add(Body("f-tag", "A store & builder for meditation apps.").text_color(kFaint).size(13)))
            .add(Row("f-cols").gap(Space::Sections)
                .add(VStack("f-c1").gap(Space::Inline)
                    .add(Label("f-c1-h", "Product").text_color(kFaint).size(12))
                    .add(Body("f-c1-a", "Builder").text_color(kMuted).href("/builder").size(14))
                    .add(Body("f-c1-b", "Store").text_color(kMuted).href("/").size(14)))
                .add(VStack("f-c2").gap(Space::Inline)
                    .add(Label("f-c2-h", "Kernel").text_color(kFaint).size(12))
                    .add(Body("f-c2-a", "C++ IR · zero deps").text_color(kMuted).size(14))
                    .add(Body("f-c2-b", "Deterministic anim").text_color(kMuted).size(14)))
                .add(VStack("f-c3").gap(Space::Inline)
                    .add(Label("f-c3-h", "Open").text_color(kFaint).size(12))
                    .add(Body("f-c3-a", "NDJSON wire protocol").text_color(kMuted).size(14))
                    .add(Body("f-c3-b", "Standalone HTML out").text_color(kMuted).size(14)))))
        .add(Row("f-bottom").gap(Space::Between).w(1100)
            .add(Body("f-copy", "© 2026 Muse · built on the valoric kernel.").text_color(kFaint).size(12))
            .add(Body("f-stack", "C++ IR kernel").text_color(kFaint).size(12)));
}

// --- Section shell: padded vertical band, optional heading row ---
inline NodeBuilder Section(std::string id, Space pad = Space::Page) {
    return VStack(std::move(id)).padding(pad).gap(Space::Between).fill(kBg);
}

} // namespace muse
#endif // MUSE_COMPONENTS_H
