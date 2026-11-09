--!strict
-- Ereve Box Reactor (1301001) in the Test Site (130030106): two Training Timus while Certified Knight (20838) runs
local tutorial = require("lib/cygnus_tutorial")

-- Two Timus per broken box
local timusPerBox = 2

if not tutorial.isStarted(user, tutorial.quest.certifiedKnight) then
	return
end
user.field:spawnMobs(tutorial.mob.trainingTimu, reactor.x, reactor.y, timusPerBox)
