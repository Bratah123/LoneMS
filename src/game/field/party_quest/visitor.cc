#include "game/field/visitor/visitor.h"

#include "game/field/party_quest/party_quest.h"

namespace lonems::game::field {

namespace {

template <VisitorMode Mode>
class VisitorModeRules final : public VisitorRules {
 public:
  VisitorModeRules() : VisitorRules(Mode) {}
};

}  // namespace

LONEMS_PARTY_QUEST_RULES(VisitorModeRules<VisitorMode::kAlienVisitors>,
                         "alien_visitors");
LONEMS_PARTY_QUEST_RULES(VisitorModeRules<VisitorMode::kUltimate>,
                         "alien_visitors_ultimate");
LONEMS_PARTY_QUEST_RULES(VisitorModeRules<VisitorMode::kChaos>,
                         "alien_visitors_chaos");

}  // namespace lonems::game::field
