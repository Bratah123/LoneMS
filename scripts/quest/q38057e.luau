--!strict
-- 38057 The Girl Who Knows Luminous, end (Lania 2159464), then 38058 in the same talk
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

maple.girlWhoKnows(npc, user, quest)
local reunion = user:quest(shade.quest.luminousReunion)
if user:questState(quest.id) == shade.kCompleted and reunion.state == shade.kNotStarted and reunion:canStart(npc.id) then
	maple.luminousReunion(npc, user, reunion)
end
