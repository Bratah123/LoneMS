--!strict
-- Forest of Beginnings (130030106) next00, the tutorial's exit: level 10 and the way to Ereve once Kiku sent the player (20839)
local tutorial = require("lib/cygnus_tutorial")

if not tutorial.reached(user, tutorial.quest.meetingWithEmpress) then
	user:speaker(tutorial.npc.kiku):sayOk("Where do you think you're going? You haven't passed Kia's test yet, and I haven't said you could leave!")
	return
end
tutorial.raiseToClassPickLevel(user)
user:warp(tutorial.field.ereve, tutorial.ereveArrivalPortal)
