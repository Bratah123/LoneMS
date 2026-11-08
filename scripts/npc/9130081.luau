--!strict
-- Haku (9130081), never placed in Map.wz: the speaker of Awakened Spirit (57461), for a click that still reaches it
local kannaJob = require("lib/kanna_advancement")

if kannaJob.haku(npc, user) then
	return
end
npc:sayOk("Kanna's the best. Got any Star Candy?", { boxChat = true })
