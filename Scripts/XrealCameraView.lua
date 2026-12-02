-- Shows the glasses' camera on the Quad widget this is attached to. Needs the XREAL Eye.
--
-- Colour (the default) uses the Eye's colour camera: 1280x720 video. It is Android only for
-- now, because it relies on the phone's video decoder.
--
-- With Colour off it uses the small greyscale tracking camera instead. The glasses only send
-- that one in short bursts, so it is of little use as a live view.
--
-- The Quad is transparent until a picture arrives.

XrealCameraView = {
    Colour = true,
}

function XrealCameraView:GatherProperties()
    return {
        { name = "Colour", type = DatumType.Bool },
    }
end

function XrealCameraView:Start()
    self.shown = false
    -- Not SetVisible(false): a hidden widget stops being ticked, and then this script would
    -- never get to show it again.
    self:SetOpacity(0)

    if Xreal == nil then
        return
    end
    self.usingColour = self.Colour and Xreal.HasColorCamera()
    if self.usingColour then
        Xreal.StartColorCamera()
    else
        Xreal.StartCamera()
        Xreal.RequestCameraStart()
    end
end

function XrealCameraView:Tick(deltaTime)
    if Xreal == nil or self.shown then
        return
    end

    -- The texture does not exist until the first frame has arrived. After that the same
    -- texture is updated in place, so it only has to be handed over once.
    local texture = Xreal.GetCameraTexture()
    if texture ~= nil then
        self:SetTexture(texture)
        self:SetOpacity(255)
        self.shown = true
    end
end

function XrealCameraView:Stop()
    if Xreal == nil then
        return
    end
    if self.usingColour then
        Xreal.StopColorCamera()
    else
        Xreal.StopCamera()
    end
end
