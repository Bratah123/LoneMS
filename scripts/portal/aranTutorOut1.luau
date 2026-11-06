--!strict
-- Ready to Leave (914000100) out00: tutorial skills 20000017 / 18, then Burning Forest 1
local aran = require("lib/aran")

if user.job == aran.job.legend then
	user:teachSkill(aran.skill.tutorial17, aran.tutorialSkillLevel)
	user:teachSkill(aran.skill.tutorial18, aran.tutorialSkillLevel)
end
user:warp(aran.field.burningForest1, "east00")
