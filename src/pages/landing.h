// The Muse landing page — the business's marketing surface, built as IR data.
//
// Every section is composed from the Builder DSL + the component registry, and
// the whole page is emitted to standalone HTML by the kernel. This is the
// proof that the IR pipeline produces a real product page, not just a demo.
#ifndef MUSE_PAGE_LANDING_H
#define MUSE_PAGE_LANDING_H

#include "../layout/builder.h"
#include "../layout/registry.h"
#include "../layout/components.h"

using namespace muse;

// The shared component registry for the marketing surface: nav + footer live
// here once and are referenced by name (the nuxt-like components/ convention).
inline Registry landing_registry() {
    Registry r;
    r.define("nav", SiteNav);
    r.define("footer", SiteFooter);
    return r;
}

inline Scene build_landing() {
    auto reg = landing_registry();
    (void)reg; // nav/footer resolved at emit time via the registry hook

    auto root = Stack("root", Dir::Vertical).fill(kBg).gap(Space::Micro);

    // --- Hero -----------------------------------------------------------------
    auto hero = Section("hero", Space::Page).gap(Space::GroupPad).cls("hero");
    auto heroRow = Row("hero-row").gap(Space::Between).w(1100).cls("hero-row");
    auto heroCopy = VStack("hero-copy").gap(Space::Within).w(560).cls("hero-copy");
    heroCopy
        .add(Tag("hero-eyebrow", "C++ IR kernel · zero deps").text_color(kAccent).size(12))
        .add(Display("hero-title",
            "Meditation apps,").size(64).text_color(kInk))
        .add(Display("hero-title2",
            "built from data.").size(64).text_color(kInk))
        .add(Body("hero-sub",
            "Muse is a store and builder for guided meditation. Compose a "
            "session in the editor and the C++ IR kernel emits a zero-dep, "
            "standalone web app. No build step. No CDN. No runtime.")
            .text_color(kMuted).size(18).w(480));
    auto heroCtas = Row("hero-ctas").gap(Space::Within);
    heroCtas
        .add(CtaBtn("hero-cta-primary", "Start building", "/builder", true))
        .add(CtaBtn("hero-cta-secondary", "Browse the store", "/", false));
    heroCopy.add(heroCtas);
    // The signature product demo: a breathing circle, live.
    auto heroArt = VStack("hero-art").gap(Space::Within).cls("hero-art")
        .add(Rounded("hero-orb").fill(kAccent).radius(120).w(240).h(240).cls("breath"))
        .add(Rounded("hero-orb-glow").fill(kAccent2).radius(160).w(320).h(320).cls("breath-glow"));
    heroRow.add(heroCopy).add(heroArt);
    root.add(hero);

    // --- How it works ---------------------------------------------------------
    auto how = Section("how", Space::Page).gap(Space::GroupPad).cls("how");
    auto howHead = VStack("how-head").gap(Space::Inline).w(640).cls("how-head");
    howHead
        .add(Label("how-label", "How it works").text_color(kAccent).size(12))
        .add(Heading("how-title", "Compose. Preview. Export.").size(44).text_color(kInk))
        .add(Body("how-sub",
            "Three steps from an idea to a hosted meditation app.")
            .text_color(kMuted).size(17));
    auto howSteps = Row("how-steps").gap(Space::Within).w(1100).wrap();
    howSteps
        .add(VStack("step-1").gap(Space::Inline).w(330).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("step-1-n", "01").text_color(kAccent).size(12))
            .add(Heading("step-1-h", "Compose").size(22).text_color(kInk))
            .add(Body("step-1-b",
                "Add a breath circle, title, and rhythm on a 400x800 canvas. "
                "Every element is a node in the IR.")
                .text_color(kMuted).size(14)))
        .add(VStack("step-2").gap(Space::Inline).w(330).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("step-2-n", "02").text_color(kTeal).size(12))
            .add(Heading("step-2-h", "Preview").size(22).text_color(kInk))
            .add(Body("step-2-b",
                "Render the scene live as you edit. Deterministic animation, "
                "every frame identical on every device.")
                .text_color(kMuted).size(14)))
        .add(VStack("step-3").gap(Space::Inline).w(330).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("step-3-n", "03").text_color(kViolet).size(12))
            .add(Heading("step-3-h", "Export").size(22).text_color(kInk))
            .add(Body("step-3-b",
                "The kernel emits one standalone HTML file. Host it anywhere, "
                "or publish it to the Muse store.")
                .text_color(kMuted).size(14)));
    how.add(howHead).add(howSteps);
    root.add(how);

    // --- Features -------------------------------------------------------------
    auto feat = Section("features", Space::Page).gap(Space::GroupPad).cls("features");
    auto featHead = VStack("feat-head").gap(Space::Inline).w(640);
    featHead
        .add(Label("feat-label", "Why the IR kernel").text_color(kAccent).size(12))
        .add(Heading("feat-title", "A new substrate for UI.").size(44).text_color(kInk))
        .add(Body("feat-sub",
            "Muse treats an interface as immutable data — a typed scene graph "
            "you can inspect, patch, and replay.")
            .text_color(kMuted).size(17));
    auto featGrid = VStack("feat-grid").gap(Space::Within).w(1100);
    auto featR1 = Row("feat-r1").gap(Space::Within).wrap();
    featR1
        .add(FeatureCard("fc-graph", "g1", kAccent, "Typed scene graph",
            "Closed enums, identity-addressed nodes, immutable scenes. The compiler is the gate."))
        .add(FeatureCard("fc-anim", "g2", kTeal, "Deterministic animation",
            "Motion over time is data on the clock edge. Same input, same output, every target."))
        .add(FeatureCard("fc-emit", "g3", kViolet, "Zero-dep export",
            "One pure function turns a scene into a self-contained page. No CDN, no build step."));
    auto featR2 = Row("feat-r2").gap(Space::Within).wrap();
    featR2
        .add(FeatureCard("fc-proto", "g4", kAccent, "NDJSON wire protocol",
            "Snapshot, Patch, Animate, Select. Drive the surface from any language."))
        .add(FeatureCard("fc-visual", "g5", kTeal, "Visual builder",
            "Drag, drop, and style nodes. Select any layer and edit its properties live."))
        .add(FeatureCard("fc-store", "g6", kViolet, "Open store",
            "Browse, fork, and publish meditation sessions. Each one a standalone app."));
    featGrid.add(featR1).add(featR2);
    feat.add(featHead).add(featGrid);
    root.add(feat);

    // --- Demo strip -----------------------------------------------------------
    auto demo = Section("demo", Space::Page).gap(Space::GroupPad).cls("demo");
    auto demoHead = VStack("demo-head").gap(Space::Inline).w(640);
    demoHead
        .add(Label("demo-label", "In the store").text_color(kAccent).size(12))
        .add(Heading("demo-title", "Ship a session in minutes.").size(44).text_color(kInk));
    auto demoRow = Row("demo-row").gap(Space::Within).w(1100).wrap();
    auto demo_card = [&](const char* id, Color bg, Color accent, const char* name,
                         const char* tag, const char* len) {
        return VStack(id).gap(Space::Inline).w(250).radius(18).cls("demo-card")
            .add(Rounded(std::string(id)+"-pv").fill(bg).radius(16).w(250).h(150)
                .add(Rounded(std::string(id)+"-orb").fill(accent).radius(28).w(56).h(56).cls("breath")))
            .add(Heading(std::string(id)+"-h", name).size(18).text_color(kInk))
            .add(Body(std::string(id)+"-t", tag).text_color(kMuted).size(13))
            .add(Label(std::string(id)+"-l", len).text_color(kFaint).size(11));
    };
    demoRow
        .add(demo_card("dc-calm", {10,20,40}, {90,160,220}, "Tide", "Oceanic 8-second cycles", "8 min"))
        .add(demo_card("dc-focus", {8,18,18}, {80,200,180}, "Focus", "Sharp inhale, short hold", "5 min"))
        .add(demo_card("dc-sleep", {10,12,28}, {120,110,200}, "Drift Off", "Exhale-biased for sleep", "10 min"))
        .add(demo_card("dc-reset", {11,16,32}, {91,140,255}, "Breathe", "4-minute box breathing", "4 min"));
    demo.add(demoHead).add(demoRow);
    root.add(demo);

    // --- CTA band -------------------------------------------------------------
    auto cta = Section("cta", Space::Page).gap(Space::GroupPad).cls("cta-band")
        .fill(rgba(91,140,255,10));
    auto ctaInner = VStack("cta-inner").gap(Space::Within).w(700);
    ctaInner
        .add(Heading("cta-h", "Build your first meditation.").size(40).text_color(kInk))
        .add(Body("cta-b",
            "Open the editor, compose a breath, and export a standalone app — "
            "all in a single afternoon.")
            .text_color(kMuted).size(17))
        .add(CtaBtn("cta-btn", "Open the builder", "/builder", true));
    cta.add(ctaInner);
    root.add(cta);

    // --- Footer ---------------------------------------------------------------
    root.add(Component("foot", "footer"));

    return PageBuilder("Muse — Meditation apps, built from data.", Layout::Flow)
        .root(root)
        .build();
}

#endif // MUSE_PAGE_LANDING_H