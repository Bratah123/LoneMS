--!strict
-- JM From tha Streetz (1052002), Kerning City: talk only, his item creation is not built
local dualBlade = require("lib/dual_blade")

if require("lib/luminous_auguries").npcTalk(npc, user) then return end

if dualBlade.isStarted(user, dualBlade.quest.helpingJm) then
	npc:sayOk("Got that #bThin Jr. Necki Skin#k yet? My customer won't wait forever. I hear #bTaeha#k sells them somewhere hidden...")
	return
end
npc:sayOk("Got some secret business to take care of? You've come to the right place... Kerning City's the place to be for dangerous transactions.")
