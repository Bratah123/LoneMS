--!strict
-- Wild Rage teaching quest (6612), Maple Mailbox
local demon = require("lib/demon")
local linkSkill = require("lib/link_skill")

linkSkill.teach(npc, quest, `#q{demon.skill.wildRage}#`)
