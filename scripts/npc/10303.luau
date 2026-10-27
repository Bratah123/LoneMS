--!strict
-- Mai (10303), Maple Road: Inside the Dangerous Forest (4000014)
local island = require("lib/maple_island")

if user:questState(island.quest.jump) == island.kStarted then
	npc:sayOk("For a little extra boost, try jumping from a #i3800572#. Use ladders and platforms to your advantage, too.")
	return
end
npc:sayOk("Once you master the basics, using them will become as natural as breathing air. Or so they say!")
