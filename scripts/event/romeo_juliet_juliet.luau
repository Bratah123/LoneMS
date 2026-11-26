--!strict
-- Romeo and Juliet party quest, Juliet's side (926110000-926110700): protect Romeo for an Alcadno Marble
local romeoJuliet = require("lib/romeo_juliet")

local side = romeoJuliet.sides.juliet

-- The loader finds a party quest by the partyQuest key in this file
local event: { [string]: any } = require("lib/romeo_juliet_event")(side)
event.partyQuest = romeoJuliet.partyQuest(side)
return event
