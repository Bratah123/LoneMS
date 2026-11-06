--!strict
-- Black Road 914000000, 914000300, 914000400-420 and 914000500: a new Legend's private, stand-alone copy
local aran = require("lib/aran")

if user.job ~= aran.job.legend then
	return
end
aran.enterSolo(user, field.id, aran.tutorialEvent)
user:setStandAlone(true)
