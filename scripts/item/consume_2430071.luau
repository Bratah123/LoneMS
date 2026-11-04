--!strict
-- Opalescent Glass Marble (2430071), Item.wz spec script consume_2430071: the Mirror of Insight of 2623
local dualBlade = require("lib/dual_blade")

local mirror = dualBlade.item.mirrorOfInsight
local worthy = dualBlade.isStarted(user, dualBlade.quest.bladeRecruit)
	and not user:hasItem(mirror)
	and math.random(100) <= dualBlade.kMirrorOfInsightRate
if not worthy then
	if user:removeItem(item.id) then
		npc:sayOk("The Opalescent Glass Marble has shattered. Nothing is inside.")
	end
	return
end
if not user:exchange({ [item.id] = -1, [mirror] = 1 }) then
	npc:sayOk("Make room in your Etc inventory first.")
	return
end
npc:sayOk("You've retrieved a #bMirror of Insight#k from the shattered Opalescent Glass Marble.")
