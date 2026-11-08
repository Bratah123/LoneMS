--!strict
-- Gaston (1402000) on the Waist Deck (915000100): offers A Proper Introduction (25000), then the way down
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

local quest = user:quest(phantom.quest.properIntroduction)
if phantom.isNewPhantom(user) and quest.state == phantom.kNotStarted then
	tutorial.offerIntroduction(npc, user, quest)
	return
end
if quest.state == phantom.kStarted then
	npc:sayOk("The guards are on high alert for any trespassers, so you will have to be quite sparing in your approach. But I'm sure you will be just fine. The hatch is right behind you, Master.")
	return
end
npc:sayOk("Lumiere is ready to fly whenever you are, Master.")
