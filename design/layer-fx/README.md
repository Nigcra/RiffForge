# Effects on every layer: a design proposal

A design for shaping each layer's sound where the layer is, the way RiffWorks did it. This is only the
design: no code yet. Open [mockup.html](mockup.html) in a browser to try it; its switches, knobs, faders
and AMP FORGE work.

Two knob styles are drawn, **Matte** and **Satin**. Everything else keeps RiffForge's look.

| Matte | Satin |
|---|---|
| ![The FX drawer with Matte knobs](space-matt.png) | ![The FX drawer with Satin knobs](space-satin.png) |
| ![AMP + CAB with Matte knobs](ampcab-matt.png) | ![AMP + CAB with Satin knobs](ampcab-satin.png) |
| ![AMP FORGE with Matte knobs](forge-matt.png) | ![AMP FORGE with Satin knobs](forge-satin.png) |

## How it works

- **FX** and **PLUGINS** on every layer. Each opens a drawer under that layer. Only one drawer is open
  at a time.
- The lane header gets a second line for these two buttons. The number on each button says how many
  effects or plugins are on, and a light strip shows that something is playing.
- **Three devices** in the FX drawer, each showing several effects at once:
  **GATE COMP DRIVE**, **AMP CAB** and **CHORUS DELAY REVERB**. The names light up on the device keys
  when an effect is on, so you see the whole layer at a glance.
- Every effect has its own picture that follows its knobs: the gate's threshold, the compressor's
  needle, the drive's clipping, the amp's tubes, the cab's mic, the chorus waves, the delay's
  repeats, the reverb's room. All of it is drawn in code, like the rest of RiffForge.
- **RACK | AMP FORGE** at the top left of the drawer. AMP FORGE is today's chain, per layer: drag
  blocks to move them, switch them off, take them out with ×, add one with +.
- On the left: the layer's preset, SAVE, PREVIOUS, A/B and STORE, MY TONES, TONE3000, COPY TO LAYERS.
- **PLUGINS** shows the layer's plugins as rack units after its effects: on/off, OPEN EDITOR, UP,
  DOWN, REMOVE and + ADD PLUGIN.
- **REC** replaces the red R for arming a layer.

![The PLUGINS drawer](plugins-satin.png)

![The knob styles, keys, light strip and switch](knobs-satin.png)

## What moves at the top

| Today | In this design |
|---|---|
| AMP RACK | Goes away as a tab. Everything in it moves into each layer's FX drawer. |
| PLUGINS | Becomes MASTER PLUGINS, for the whole mix. Plugins for one guitar sit on its layer. |
| TUNER | Stays as it is. |

## What the plan has to settle

- **The FX strips in 2.4.4.** Layer, riff and song FX arrived while this was being drawn. They cover
  part of the same ground. Two ways they could meet: the drawer becomes the editor for a layer's FX
  strip, its seven slots grouped into devices, with the amp, AMP FORGE and plugins per layer as a later
  step; or the layer's amp chain and its FX strip sit side by side in the drawer, as RACK, AMP FORGE
  and FX. Your call.
- **What you hear while playing.** Today the live sound comes from the AMP RACK. Here it would be the
  armed layer's effects. With no layer armed, it needs a clear rule.
- **Older songs sound the same.** Their takes already have the tone recorded in. Their layers have to
  open with the effects off, or the guitar goes through an amp twice.
- **AMP and CAB need the dry guitar,** which takes have had since 2.2. On older takes both stay locked,
  with a short note.
- **The rest of the AMP RACK.** HEAR IT isn't needed when effects always play live. PRINT TONE needs a
  new place, perhaps as a way to freeze a layer. RACK can only show the standard order, so a free
  chain opens in AMP FORGE.
- **CPU.** A NAM amp on every layer adds up quickly. Freezing a layer would help.
- **Plugins belong to a riff.** Every riff has its own layers, so one plugin in five riffs is five
  instances (five helper programs for Legacy VST). Share them by layer name, or load only the playing
  riff's?
- **Timing and tails.** Layers with different latency have to stay together. Delay and reverb should
  ring on across the loop and into the next riff.
- **MASTER PLUGINS is no longer the guitar.** Today the PLUGINS chain is on the guitar and gets
  recorded. Older songs need a clear place for it.
- **Deleting a layer.** The X doesn't fit in the new lane header. Delete still works, and the
  right-click menu could have it too.
- **Every theme.** The knobs need a plain form for the flat themes, Bloom in the Window included.
- **Everywhere else:** export and stems, COMP, undo, copying layers, MIX TO ALL RIFFS.

## Open questions

1. Matte or Satin?
2. Is MASTER PLUGINS the right name?
3. Should the drums and the Virtual Bassist get FX and PLUGINS too?
4. One drawer open at a time, or several?
