--!strict
-- Teaching Terms and Conditions Link (6610), start script, Maple Mailbox (9010023): it starts and ends at once, then the notice
local angelicBuster = require("lib/angelic_buster")

if not angelicBuster.completeTalk(quest) then
	return
end
npc:sayOk(`#b#q{angelicBuster.skill.termsAndConditionsLink}##k is the Angelic Buster's Link Skill: #e"Use your mastery of contract law to make Eskalade boost Attack Power for a short time."#n You learned it with your path, so there is nothing more to do.`)
