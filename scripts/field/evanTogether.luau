--!strict
-- Front Yard (100030102), every entry: an Evan Jr back from the Lush Forest holds the Dragon Egg
local evan = require("lib/evan")

if user.job == evan.job.evanJr and user:quest(evan.quest.rescuingThePiglet).state == evan.kCompleted then
	evan.receiveDragonEgg(user)
end
