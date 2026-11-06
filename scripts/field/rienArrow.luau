--!strict
-- Dangerous Forest (140010000): the arrow toward Rien for a Legend, once
local aran = require("lib/aran")

if user.job == aran.job.legend then
	aran.balloonOnce(user, "rienArrow", "tutorialArrow3")
end
