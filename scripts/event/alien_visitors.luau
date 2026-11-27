--!strict
-- Alien Visitors (PQuest 17206): the waiting room, Bizarre Alien Dimension 1 to 5 and the result room
local alienVisitors = require("lib/alien_visitors")

-- The loader finds a party quest by the partyQuest key in this file
local event = alienVisitors.event("normal")
event.partyQuest = alienVisitors.partyQuest("normal")
return event
