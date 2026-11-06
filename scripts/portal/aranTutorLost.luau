--!strict
-- Dead End Forest (914000300) tutor00: the click hint toward the Lost Kid, once
local aran = require("lib/aran")

if aran.firstTime(user, "lost") then
	user:showReservedEffect(aran.scenePath("ClickChild"))
end
