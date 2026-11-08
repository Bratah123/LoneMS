--!strict
-- Kobayakawa Takakage (9130030), Momijigaoka: the Spirit Shroom of Awakened Spirit (57461)
local kannaJob = require("lib/kanna_advancement")

if kannaJob.takakage(npc, user) then
	return
end
npc:sayOk("I am Kobayakawa Takakage of the Mouri clan. If you need anything for the road, just ask.")
