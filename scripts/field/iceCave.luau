--!strict
-- Ice Cave (140090000): the hero wakes from the dream without its tutorial skills and forced stats
local aran = require("lib/aran")

if user.job ~= aran.job.legend then
	return
end
aran.forgetTutorialSkills(user)
user:resetForcedStat()
