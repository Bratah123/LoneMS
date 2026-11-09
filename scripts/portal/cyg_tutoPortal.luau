--!strict
-- Forest of Beginnings (130030101) next00: the way to the Physical Training Yard once What's Next? (20827) is taken
local tutorial = require("lib/cygnus_tutorial")

if not tutorial.reached(user, tutorial.quest.whatsNext) then
	user:speaker(tutorial.npc.kimu):sayOk("Not so fast! We're not done here yet. Talk to me when Kinu's class is over and I'll tell you what's next.")
	return
end
user:warp(tutorial.field.physicalTrainingYard, 0)
