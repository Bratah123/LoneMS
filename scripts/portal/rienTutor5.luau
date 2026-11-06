--!strict
-- Cold Forest 5 (140090500) tutor00: the tutor says she goes on ahead to town, once
local aran = require("lib/aran")

-- LP 603 text balloon width and how long it stays
local tutorWidth = 200
local tutorMs = 4000

if aran.firstTime(user, "rienTutor5") then
	user:tutorSay("You're very close to town. I'll head over there first since I have some things to take care of. You take your time.", tutorWidth, tutorMs)
end
