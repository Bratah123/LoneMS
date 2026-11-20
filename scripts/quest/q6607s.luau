--!strict
-- Knight's Watch teaching quest (6607), Maple Mailbox
local advancement = require("lib/mihile_advancement")
local linkSkill = require("lib/link_skill")

linkSkill.teach(npc, quest, `#q{advancement.skill.knightsWatch}#`)
