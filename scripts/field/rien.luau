--!strict
-- Rien (140000000): a Legend's click hint toward Lilin before 21014, toward the Giant Polearm after 21100
local aran = require("lib/aran")
local story = require("lib/aran_story")

if user.job ~= aran.job.legend then
	return
end
if user:questState(aran.quest.lilinsAccount) == aran.kNotStarted then
	if aran.firstTime(user, "clickLilin") then
		user:showReservedEffect(aran.scenePath("ClickLilin"))
	end
	return
end
if aran.isCompleted(user, aran.quest.fiveHeroes) then
	story.pointAtPolearm(user)
end
