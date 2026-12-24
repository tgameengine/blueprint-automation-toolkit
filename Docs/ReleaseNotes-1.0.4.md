# Blueprint Automation Toolkit 1.0.4

## Component attachments

Attach a Blueprint scene component to a parent component, mesh socket or
skeletal bone. BAT validates the target before changing the Blueprint. You
can use the same checks in automation plans, Editor Utility Blueprints and
Unreal Python. See the [component scripting example](ComponentScripting.md).

## Asset imports and audio

BAT now queues asset operations on the editor tick and checks Play In Editor
again before writing. If you see `pie_edit_blocked`, stop play and resubmit
the request. Stopping the server cancels queued work.

Set looping on imported WAV files and inspect the Sound Wave's source
duration, sample rate, channel count and loop setting. See the
[asset pipeline guide](AssetPipeline.md#sound-wave-loops).

This release also includes a [guide to complex animation workflows](ComplexAnimationPrompting.md).
Use the Win64 editor package for your Unreal Engine version, from 5.5 through 5.9.
