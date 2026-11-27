--!strict
-- Alien Visitors, Chaos: the Ultimate run for a party of Lv. 250 and above
local alienVisitors = require("lib/alien_visitors")

-- The loader finds a party quest by the partyQuest key in this file
local event = alienVisitors.event("chaos")
event.partyQuest = alienVisitors.partyQuest("chaos")
return event
