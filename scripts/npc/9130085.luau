--!strict
-- Uesugi Kenshin (9130085), Maple Hill Road 2: the end of 57410 and 57411
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("The enemy is near. Keep your guard up.")
