--!strict
-- Mai (10302), Maple Road: Inside the Small Forest (4000013)
local island = require("lib/maple_island")

if user:questState(island.quest.hunting) == island.kStarted then
	npc:sayOk("Try it out by pressing #b[Ctrl]#k to smack those #bJr. Sentinels#k to the right, er, left, I mean, right! Sorry, I get confused sometimes.")
	return
end
npc:sayOk("Even the greatest hero starts at the bottom. That's what I keep telling myself!")
