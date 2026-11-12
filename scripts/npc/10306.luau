--!strict
-- Sugar (10306), Maple Road: Port (4000031) and the Sangri-La (4000032)
local island = require("lib/maple_island")

-- The Sangri-La has no exit, so a started 32216 whose sail was cut short sails here
if user.fieldId == island.field.sangriLa and user:questState(island.quest.victoriaOrBust) == island.kStarted then
	npc:sayNext("The ship is ready to set sail!")
	island.sail(user)
end
npc:sayOk("I've never left Maple Island before. It's so scary!")
