--!strict
-- Edelstein Fruit Trees (reactor 3102000): an Acorn for Request from a Doctor (23003)
local resistance = require("lib/resistance")

-- Quest.wz Check 23003 asks for 5 Acorns
local acornsNeeded = 5

if resistance.isStarted(user, resistance.quest.doctor) and user:itemCount(resistance.item.acorn) < acornsNeeded then
	reactor:dropItem(resistance.item.acorn)
end
