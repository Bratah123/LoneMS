--!strict
-- Terms and Conditions teaching quest (6610), Maple Mailbox
local angelicBuster = require("lib/angelic_buster")
local linkSkill = require("lib/link_skill")

linkSkill.teach(npc, quest, `#q{angelicBuster.skill.termsAndConditions}#`)
