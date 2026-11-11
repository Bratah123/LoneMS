local mercedes = require("lib/mercedes")
local tutorial = require("lib/mercedes_tutorial")

return {
    fields = mercedes.tutorialFields,
    returnField = mercedes.field.battle,
    onEnter = function(instance: Instance, user: User, fieldId: number)
        if user.job == mercedes.job.beginner and fieldId <= mercedes.field.chamber then
            user:setForcedStat(tutorial.tutorialStats)
        end
    end,
}
