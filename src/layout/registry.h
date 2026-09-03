// Muse component registry — the "components/" directory, as a C++ registry.
//
// A component is a named, reusable IR fragment (a NodeBuilder factory). Pages
// reference them by name via Component("nav","site-nav"); the emitter resolves
// them at emit time through this registry. Aviation: an unknown component name
// renders as an empty placeholder, never a crash.
#ifndef MUSE_REGISTRY_H
#define MUSE_REGISTRY_H

#include "builder.h"

#include <functional>
#include <map>
#include <string>

namespace muse {

class Registry {
    using Factory = std::function<NodeBuilder()>;
    std::map<std::string, Factory> map_;
public:
    // Register a named component factory. Returns *this for fluent setup.
    Registry& define(std::string name, Factory f) {
        map_[std::move(name)] = std::move(f);
        return *this;
    }

    bool has(const std::string& name) const { return map_.count(name) != 0; }

    // Resolve a component to a built fragment (a NodeBuilder that OWNS its
    // subtree via its `kids`). Unknown name -> invisible placeholder so the
    // page still renders. Never crashes.
    NodeBuilder build(const std::string& name) const {
        auto it = map_.find(name);
        if (it == map_.end()) {
            Node n; n.id = NodeId("unknown-" + name); n.name = name;
            n.kind = NodeKind::Stack; n.style.visible = false;
            return NodeBuilder(n);
        }
        return it->second();
    }

    // An emitter resolve hook bound to this registry.
    std::function<NodeBuilder(const std::string&)> resolver() const {
        return [this](const std::string& name) { return this->build(name); };
    }
};

} // namespace muse
#endif // MUSE_REGISTRY_H
