--!strict
-- Burning Forest 2 (914000210) west00: tutorial skill 20000016, then Burning Forest 3
local aran = require("lib/aran")

if user.job == aran.job.legend then
	user:teachSkill(aran.skill.tutorial16, aran.tutorialSkillLevel)
end
user:warp(aran.field.burningForest3, "east00")
