--!strict
-- Naoe Kanetsugu (9130082), Unfamiliar Hillside: 57400 and 57401
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("Master Kenshin... I can't shake the feeling that she's lost somewhere in this place, calling out for me.")
