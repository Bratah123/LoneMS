--!strict
-- Naoe Kanetsugu (9130092), Orbis: 57428, 57429 and 57434
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("Nobunaga's influence is spreading across all of Maple World. We must keep watch.")
