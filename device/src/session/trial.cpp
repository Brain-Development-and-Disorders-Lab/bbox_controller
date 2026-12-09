#include "session/trial.h"

#include <map>

#include "session/trials/interval_trial.h"
#include "session/trials/stage_01_trial.h"
#include "session/trials/stage_02_trial.h"
#include "session/trials/stage_03_trial.h"
#include "session/trials/stage_04_trial.h"

namespace {
    using Factory = std::unique_ptr<Trial> (*)();

    template <class T>
    std::unique_ptr<Trial> make() {
        return std::make_unique<T>();
    }

    // Training stages implemented on the device, by stage number. Each is a trial class in `trials/`.
    const std::map<int, Factory> kStages = {
        {1, make<Stage01Trial>},
        {2, make<Stage02Trial>},
        {3, make<Stage03Trial>},
        {4, make<Stage04Trial>},
    };

    /// The factory for a timeline item, null if it isn't implemented
    Factory factory(const TimelineItem& item) {
        if (item.type == TrialType::Interval) {
            return make<IntervalTrial>;
        }
        const auto it = kStages.find(item.stage.value_or(0));
        return it != kStages.end() ? it->second : nullptr;
    }
}

bool isImplemented(const TimelineItem& item) {
    return factory(item) != nullptr;
}

std::unique_ptr<Trial> createTrial(const TimelineItem& item) {
    const Factory create = factory(item);
    return create ? create() : nullptr;
}
