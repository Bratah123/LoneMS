--!strict
-- Dangerous Forest (140010000) east00: into Rien, beside Lilin until Lilin's Account (21014) is done
local aran = require("lib/aran")

if aran.isCompleted(user, aran.quest.lilinsAccount) or user.job ~= aran.job.legend then
	user:warp(aran.field.rien, "west00")
end
user:warp(aran.field.rien, "st00")
