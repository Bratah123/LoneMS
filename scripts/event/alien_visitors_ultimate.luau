--!strict
-- Alien Visitors, Ultimate: the same seven fields with a party of up to 6 and a potion cool time
local alienVisitors = require("lib/alien_visitors")

-- The loader finds a party quest by the partyQuest key in this file
local event = alienVisitors.event("ultimate")
event.partyQuest = alienVisitors.partyQuest("ultimate")
return event
