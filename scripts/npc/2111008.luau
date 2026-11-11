--!strict
-- Bedin (2111008), Alcadno Society (261010000): the Jett Some Assembly Required (53243) without the bulb
local jett = require("lib/jett")

local assembly = user:quest(jett.quest.assembly)
if jett.isJett(user) and assembly.state == jett.kStarted then
	jett.finishAssembly(npc, user, assembly)
	return
end
npc:sayOk("Make your position clear! Are you Zenumist or Alcadno?")
