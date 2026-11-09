--!strict
-- Knight's Orientation (20821) start, Kimu (1102101) in the Knight Orientation Area (130030100): find Kiku
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("This is the ceremony where we welcome all the newbie knights. We need to find Training Instructor Kiku. He's gotta be around here somewhere...")
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
npc:sayOk("Having a hard time finding Kiku? You should use that NPC button next to your map! Just click on Kiku and you'll see an arrow!\r\nHurry up and go say hi before he gets grumpy!")
