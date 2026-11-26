--!strict
-- Romeo and Juliet party quest, Romeo's side (926100000-926100700): protect Juliet for a Zenumist Marble
local romeoJuliet = require("lib/romeo_juliet")

local side = romeoJuliet.sides.romeo

-- The loader finds a party quest by the partyQuest key in this file
local event: { [string]: any } = require("lib/romeo_juliet_event")(side)
event.partyQuest = romeoJuliet.partyQuest(side)
return event
