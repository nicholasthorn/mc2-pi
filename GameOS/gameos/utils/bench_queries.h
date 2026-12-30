#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace bench {

enum Part { Other, World, Ui };

struct Sample {
    double total = -1;
    double world = -1;
    double ui = -1;
};

// One non-nested elapsed query at a time. Keep the originating frame
// number until every part has completed. A busy ring drops a sample.
template<class Driver, std::size_t Depth = 8>
class Queries {
    static constexpr unsigned parts = 12;
    struct Slot {
        std::size_t frame = 0;
        double submitted = 0;
        unsigned count = 0;
        std::array<Part, parts> kind{};
    };
    std::array<Slot, Depth> slots{};
    Driver& driver;
    Slot* active = nullptr;
    unsigned offset = 0;

    void open(Part kind) {
        const unsigned i = active->count++;
        active->kind[i] = kind;
        driver.begin(offset + i);
    }

public:
    static constexpr unsigned capacity = parts * Depth;
    std::vector<Sample> results;

    explicit Queries(Driver& d) : driver(d) {}

    void collect() {
        const bool reset = driver.disjoint();
        for (unsigned i = 0; i < Depth; ++i) {
            auto& slot = slots[i];
            if (slot.count == 0) continue;
            if (reset) {
                slot.count = 0;
                continue;
            }
            // Results of earlier queries of this type are available first.
            if (!driver.available(i * parts + slot.count - 1)) continue;
            Sample value{0, 0, 0};
            for (unsigned j = 0; j < slot.count; ++j) {
                const double ms = driver.milliseconds(i * parts + j);
                value.total += ms;
                if (slot.kind[j] == World) value.world += ms;
                if (slot.kind[j] == Ui) value.ui += ms;
            }
            // Some software drivers return a clock origin for the first
            // query. Allow 1 ms for host timer resolution and clock drift.
            if (value.total <= driver.now() - slot.submitted + 1.0)
                results[slot.frame] = value;
            slot.count = 0;
        }
    }

    void start(std::size_t frame) {
        collect();
        results.resize(frame + 1);
        const auto index = frame % Depth;
        if (slots[index].count) return;
        active = &slots[index];
        active->frame = frame;
        active->submitted = driver.now();
        offset = static_cast<unsigned>(index) * parts;
        open(Other);
    }

    void change(Part kind) {
        if (!active) return;
        driver.end();
        if (active->count == parts) {
            active->count = 0;
            active = nullptr;
            return;
        }
        open(kind);
    }

    void finish() {
        if (active) driver.end();
        active = nullptr;
    }
};

} // namespace bench
