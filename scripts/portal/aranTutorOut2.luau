--!strict
-- Burning Forest 1 (914000200) west00: tutorial skills 20000014 / 15, then Burning Forest 2
local aran = require("lib/aran")

if user.job == aran.job.legend then
	user:teachSkill(aran.skill.tutorial14, aran.tutorialSkillLevel)
	user:teachSkill(aran.skill.tutorial15, aran.tutorialSkillLevel)
end
user:warp(aran.field.burningForest2, "east00")
