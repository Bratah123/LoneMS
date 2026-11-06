--!strict
-- Dangerous Forest (140010000) west00: deeper in once Lilin's Account (21014) is done, or for other jobs
local aran = require("lib/aran")

if user.job ~= aran.job.legend or aran.isCompleted(user, aran.quest.lilinsAccount) then
	user:warp(aran.field.puosForest, "east00")
end
user:message("You must complete the quest before proceeding to the next map.", "notice")
