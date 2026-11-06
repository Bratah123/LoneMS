--!strict
-- Wounded Soldier's Camp (914000000) tutor01: the balloon sound and legendBalloon2, once
local aran = require("lib/aran")

if aran.firstTime(user, "mono1") then
	user:fieldSound("Aran/balloon")
	user:showAvatarOriented(aran.guidePath("legendBalloon2"))
end
