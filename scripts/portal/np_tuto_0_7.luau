--!strict
-- Wrecked Airship 1 (552000030) out00: the hatch to Wrecked Airship 2, once Black Bark was met
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if not tutorial.hasDone(user, tutorial.blackBarkKey) then
	user:speaker(tutorial.npc.blackBark):sayOk("(Someone is moving around down there. I'd better find out where I am before I go anywhere.)", { playerSpeaks = true })
	return
end
user:warp(tutorial.field.wreckedAirship2)
