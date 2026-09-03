// The builder entrance — the gateway into the visual editor. Built as IR.
#ifndef MUSE_PAGE_BUILDER_H
#define MUSE_PAGE_BUILDER_H

#include "../layout/builder.h"
#include "../layout/registry.h"
#include "../layout/components.h"

using namespace muse;

inline Registry builder_registry() {
    Registry r;
    r.define("nav", SiteNav);
    r.define("footer", SiteFooter);
    return r;
}

inline Scene build_builder_entrance() {
    auto root = Stack("root", Dir::Vertical).fill(kBg).gap(Space::Micro);

    // Hero: promise of the editor.
    auto hero = Section("b-hero", Space::Page).gap(Space::GroupPad).cls("b-hero");
    auto hInner = VStack("b-hero-inner").gap(Space::Within).w(720);
    hInner
        .add(Tag("b-eyebrow", "The Muse builder").text_color(kAccent).size(12))
        .add(Display("b-title", "Design a meditation,").size(60).text_color(kInk))
        .add(Display("b-title2", "node by node.").size(60).text_color(kInk))
        .add(Body("b-sub",
            "A 400x800 canvas. Drop in a breath circle, a title, a rhythm — then "
            "the C++ IR kernel emits a standalone, zero-dep web app you can host "
            "anywhere or publish to the store.")
            .text_color(kMuted).size(18).w(560));
    auto hCtas = Row("b-ctas").gap(Space::Within);
    hCtas
        .add(CtaBtn("b-cta-1", "Open the editor", "/build/new", true))
        .add(CtaBtn("b-cta-2", "See an example", "/app/aurora873", false));
    hInner.add(hCtas);
    hero.add(hInner);
    root.add(hero);

    // Canvas preview: a static IR-rendered meditation stage, to show the output.
    auto prev = Section("b-preview", Space::Page).gap(Space::GroupPad).cls("b-preview");
    auto prevHead = VStack("b-preview-head").gap(Space::Inline).w(640);
    prevHead
        .add(Label("b-prev-label", "What you build").text_color(kAccent).size(12))
        .add(Heading("b-prev-title", "A real app, from data.").size(40).text_color(kInk));
    prev.add(prevHead);
    auto stage = VStack("b-stage").gap(Space::Micro).w(400).h(800).radius(28)
        .fill({11,16,32,255}).padding(Space::Within).cls("b-stage");
    stage
        .add(Rounded("b-glow").fill(kAccent2).radius(140).w(280).h(280).cls("breath-glow"))
        .add(Rounded("b-circle").fill(kAccent).radius(100).w(200).h(200).cls("breath"))
        .add(Heading("b-stage-title", "Breathe").size(30).text_color(kInk))
        .add(Body("b-stage-sub", "4-minute reset").text_color(kMuted).size(15))
        .add(Label("b-stage-hint", "tap begin").text_color(kFaint).size(13));
    prev.add(stage);
    root.add(prev);

    // Workflow steps.
    auto how = Section("b-how", Space::Page).gap(Space::GroupPad).cls("b-how");
    auto howHead = VStack("b-how-head").gap(Space::Inline).w(640);
    howHead
        .add(Label("b-how-label", "How the builder works").text_color(kAccent).size(12))
        .add(Heading("b-how-title", "IR in, app out.").size(40).text_color(kInk));
    auto howRow = Row("b-how-row").gap(Space::Within).w(1100).wrap();
    howRow
        .add(VStack("b-s1").gap(Space::Inline).w(250).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("b-s1-n", "1").text_color(kAccent).size(12))
            .add(Heading("b-s1-h", "Compose on the canvas").size(20).text_color(kInk))
            .add(Body("b-s1-b", "Add nodes, drag to position, style every property.")
                .text_color(kMuted).size(14)))
        .add(VStack("b-s2").gap(Space::Inline).w(250).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("b-s2-n", "2").text_color(kTeal).size(12))
            .add(Heading("b-s2-h", "Live preview").size(20).text_color(kInk))
            .add(Body("b-s2-b", "Render the scene in place as you edit each node.")
                .text_color(kMuted).size(14)))
        .add(VStack("b-s3").gap(Space::Inline).w(250).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("b-s3-n", "3").text_color(kViolet).size(12))
            .add(Heading("b-s3-h", "Publish").size(20).text_color(kInk))
            .add(Body("b-s3-b", "The kernel stores the IR and emits a hosted app.")
                .text_color(kMuted).size(14)))
        .add(VStack("b-s4").gap(Space::Inline).w(250).padding(Space::Within)
            .radius(18).border(1, kLine)
            .add(Tag("b-s4-n", "4").text_color(kAccent).size(12))
            .add(Heading("b-s4-h", "Share anywhere").size(20).text_color(kInk))
            .add(Body("b-s4-b", "A standalone HTML file. No build step, no runtime.")
                .text_color(kMuted).size(14)));
    how.add(howHead).add(howRow);
    root.add(how);

    root.add(Component("foot", "footer"));

    return PageBuilder("Build a meditation — Muse", Layout::Flow).root(root).build();
}

#endif // MUSE_PAGE_BUILDER_H