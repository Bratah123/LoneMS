--!strict
-- Naoe Kanetsugu (9130093), Honnou-ji Eastern Wall: 57436 and 57437
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("I shall remain here to protect the escape route.")
