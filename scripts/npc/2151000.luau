--!strict
-- Elex (2151000), Basic Training Instructor at the Training Room Entrance
local demonJob = require("lib/demon_advancement")

if demonJob.elex(npc, user) then
	return
end
npc:sayOk("Training is the backbone of the Resistance. Push yourself in the training rooms, and you'll be ready when the Black Wings come knocking.")
