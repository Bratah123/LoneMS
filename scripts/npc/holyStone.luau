--!strict
-- Holy Stone (2030006), Holy Ground at the Snowfield (211040401). It opens
-- the way to the 3rd job test while a 3rd job quest is in progress, in a
-- Dimensional World of the user's own
local advancement = require("lib/job_advancement")

if not advancement.hasThirdJobQuest(user) then
	npc:sayOk("#b(A mysterious energy surrounds this stone.)#k")
	return
end
if npc:askYesNo("#b(A mysterious energy surrounds this stone. Do you want to touch it?)#k") then
	user:createInstance("third_job")
end
