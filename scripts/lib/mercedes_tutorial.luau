local mercedes = require("lib/mercedes")
local direction = require("lib/direction")
local tutorial = {}
local fields = mercedes.field
local speakers = mercedes.npc

tutorial.tutorialStats = { str = 999, dex = 999, int = 999, luk = 999, pad = 255, acc = 999, eva = 999, speed = 123, jump = 140 }

local battleLines = {
    { speaker = speakers.freud, text = "The Black Mage is sealed, Mercedes. We won... but the curse is spreading." },
    { player = true, text = "Freud! Afrien! Hold on. We must get everyone out of here." },
    { speaker = speakers.afrien, text = "Freud has used all his strength. I will protect him. Return to your people." },
    { player = true, text = "I can feel the curse draining my strength. Are the Elves in danger as well?" },
    { speaker = speakers.freud, text = "Do not lose hope. The seal will hold. Protect Elluel, Mercedes." },
    { player = true, text = "I will not let our sacrifice be in vain. I must return to Elluel!" },
}

function tutorial.battle(user: User, step: number)
    if user.job ~= mercedes.job.beginner or user.fieldId ~= fields.battle then
        return
    end
    if mercedes.marked(user, 24008) then
        user:warp(fields.throne)
    end
    if user.instanceId == 0 then
        user:createInstance("mercedes_tutorial", fields.battle)
    end
    if step == 0 then
        direction.begin(user, { lock = false })
    end
    direction.talk(user, { battleLines[step + 1] })
    if step == 5 then
        direction.finish(user)
        user:warp(fields.frozenElluel)
    end
    direction.walkTo(user, "right")
end

function tutorial.elders(user: User)
    if user.job ~= mercedes.job.beginner or mercedes.marked(user, 24007) then
        return
    end
    direction.begin(user, { lock = false })
    direction.talk(user, {
        { player = true, text = "Elluel... Everyone is freezing! The Black Mage's curse reached us here." },
        { speaker = speakers.philius, text = "Your Majesty, we shared your decision to fight. This burden belongs to all the Elves." },
        { speaker = speakers.astilda, text = "Do not blame yourself. The Black Mage would have come for us eventually." },
        { speaker = speakers.danika, text = "We will survive together. No curse can last forever!" },
        { speaker = speakers.philius, text = "We must seal the village and sleep until the curse weakens. Speak with Astilda first." },
    })
    mercedes.mark(user, 24007)
    direction.finish(user)
end

function tutorial.elluel(user: User)
    if user.job ~= mercedes.job.beginner then
        return
    end
    if user.instanceId == 0 then
        user:createInstance("mercedes_tutorial", user.fieldId)
    end
    if not mercedes.marked(user, 24007) then
        tutorial.elders(user)
    end
end

function tutorial.music(npc: Npc, user: User, quest: Quest)
    if user.job ~= mercedes.job.beginner or user:quest(24000).state ~= 1 then
        npc:sayOk("The music box is quiet.")
        return
    end
    npc:sayNext("The familiar melody fills the frozen village. Perhaps it will comfort everyone as they fall asleep.")
    if mercedes.start(npc, quest) then
        quest:forceComplete()
    end
end

function tutorial.barrier(npc: Npc, user: User, quest: Quest)
    if user.job ~= mercedes.job.beginner or user:quest(24002).state ~= 1 then
        return
    end
    npc:sayNext("The barriers are in place. Elluel will remain hidden while the Elves sleep.")
    if mercedes.start(npc, quest) then
        quest:forceComplete()
    end
end

function tutorial.philius(npc: Npc, user: User, quest: Quest)
    npc:sayNext("Thank you, Your Majesty. Our people are ready. Please rest in the Royal Chamber. We will meet again when the curse lifts.")
    mercedes.complete(npc, quest)
end

function tutorial.forest(user: User)
    if user.job ~= mercedes.job.beginner or user:quest(24001).state ~= 1 then
        return
    end
    if user.instanceId == 0 then
        user:createInstance("mercedes_slimes", fields.slimes)
    end
    local remaining = math.max(0, 10 - (tonumber(user:quest(24001).record) or 0))
    if remaining > 0 and user.field:mobCount(9300422) == 0 then
        user.field:spawnMobs(9300422, -2300, 0, remaining)
    end
end

function tutorial.chamber(user: User)
    if user.job ~= mercedes.job.beginner or user:quest(24005).state ~= 1 then
        return
    end
    if user.instanceId == 0 then
        user:createInstance("mercedes_tutorial", fields.chamber)
    end
    direction.begin(user, { lock = false })
    direction.talk(user, { { player = true, text = "I must endure this curse. When I awaken, I will restore my people and keep my promise." } })
    user:showReservedEffect("Effect/Direction5.img/mersedesTutorial/Scene0", true)
    user:delay(14000)
    mercedes.mark(user, 24008)
    direction.finish(user)
    user:warp(fields.sleep)
end

function tutorial.sleep(user: User, nextField: number)
    if user.job ~= mercedes.job.beginner or not mercedes.marked(user, 24008) then
        return
    end
    direction.begin(user)
    user:showReservedEffect("Effect/Direction5.img/mersedesTutorial/Scene1", true)
    user:delay(3500)
    direction.finish(user)
    user:warp(nextField)
end

function tutorial.movie(user: User)
    if user.job ~= mercedes.job.beginner or not mercedes.marked(user, 24008) then
        return
    end
    user:playVideo("Mercedes.avi")
    user:warp(fields.throne)
end

function tutorial.awaken(user: User)
    if user.job ~= mercedes.job.beginner or mercedes.marked(user, 24009) or not mercedes.marked(user, 24008) then
        return
    end
    local npc = user:speaker(0)
    local gifts = { [mercedes.medal.awakening] = 1 }
    if not user:canExchange(gifts) then
        npc:sayOk("Make one slot in your Equip inventory, then enter the Royal Chamber again.")
        return
    end
    local quest = user:quest(24005)
    if quest.state ~= 2 and not quest:complete() then
        return
    end
    user:resetForcedStat()
    if user.level < 10 then
        user:gainExp(user:expToLevel(10))
    end
    if not user:setJob(mercedes.job.first) then
        return
    end
    user:exchange(gifts)
    for _, id in mercedes.tutorialSkills do
        user:removeSkill(id)
    end
    mercedes.mark(user, 24009)
    direction.begin(user, { lock = false })
    direction.talk(user, {
        { player = true, text = "How long have I slept? The curse has weakened, but everyone else is still frozen." },
        { player = true, text = "My strength is gone... I am only level 10. I must train again and discover what happened to the world." },
    })
    direction.finish(user)
end

return tutorial
