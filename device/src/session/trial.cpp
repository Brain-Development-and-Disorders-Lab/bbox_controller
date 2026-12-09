#include "session/trial.h"

#include "session/trials/interval_trial.h"
#include "session/trials/stage_01_trial.h"
#include "session/trials/stage_02_trial.h"
#include "session/trials/stage_03_trial.h"
#include "session/trials/stage_04_trial.h"

std::unique_ptr<Trial> createTrial(const TimelineItem& item) {
    if (item.type == TrialType::Interval) {
        return std::make_unique<IntervalTrial>();
    }
    switch (item.stage.value_or(0)) {
        case 1:
            return std::make_unique<Stage01Trial>();
        case 2:
            return std::make_unique<Stage02Trial>();
        case 3:
            return std::make_unique<Stage03Trial>();
        case 4:
            return std::make_unique<Stage04Trial>();
    }
    return nullptr;
}
