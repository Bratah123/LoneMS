--!strict
-- The Path of Bravery (20822) end, Kimu (1102101): the Orientation is over, on to the Forest of Beginnings (130030101)
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("Did you meet up with Kiku? He seems tough, but he's a total softy.")
npc:sayNext("The orientation's almost over. You wanna go ahead and get started on your training? Follow me!")
if not quest:complete() then
	return
end
user:warp(tutorial.field.forestOfBeginnings, 0)
