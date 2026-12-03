# Visual techniques: a reusable resource as a class project

Six sessions; each can be a short workshop or expanded into a longer studio assignment. The sequence starts with existing examples and ends with a contribution that somebody else can reproduce.

[The Vibes Are People](https://thevibesarepeople.com/) supplies the independent reference collection: People, Ingredients, Languages & tools, Open research & source, and explicitly experimental research. OpenToy supplies implementations, device adapters and build evidence — anchored by the [Visual Techniques Catalog](catalog.json), the standalone [Vibes OpenToy App](../../projects/vibes/README.md), the [Browser WASM Viewer](https://yury-g.github.io/OpenToy-Coursework/vibes/), the [Device Capability Matrix](devices.json), and the [Maintainer Guide](MAINTAINER.md). A source link connects these roles; it does not transfer a source's reuse rights.

## 1. Recognize an example and follow its credits

Compare the Vibes [dithering](https://thevibesarepeople.com/#recipe=Dithering+as+art), [halftone](https://thevibesarepeople.com/#recipe=Halftone+systems) and [moiré](https://thevibesarepeople.com/#recipe=Moir%C3%A9) studies. Read the mechanism, then follow one person and the source supporting that person's specific role.

**Exercise:** Describe a visible result without using an aesthetic label alone. Identify a historical contribution, an algorithm reference and the author of the implementation being run. Mark any unresolved claim.

**Observable outcome:** Another reader can follow each credit to evidence and distinguish an original method, an artistic use, a teaching contribution and a new implementation. Shared institutions or similar images do not establish collaboration or influence.

## 2. Turn tone into marks

Reuse the [original OLED Dither Browser](https://b.parsons.edu/~gitmany/lab/dither-contact-v6/) and OpenToy's port. Hold the effect, parameters and time fixed while comparing threshold, Bayer, Floyd–Steinberg, Atkinson and clustered halftone. The source's “Blue Noise 8x8” label is a source label; a table name alone does not verify its spectrum.

**Exercise:** Compare a smooth ramp and the Ocean scene under three algorithms, then repeat at a different native resolution. Record input, algorithm, seed where relevant and frame/time.

**Observable outcome:** Explain differences in texture, tonal coverage and edge behavior. Distinguish changing a dither kernel from enlarging an already dithered bitmap. Report original-source endpoint quirks separately from deliberate corrections.

## 3. Change scale and expose interference

Use the Vibes [moiré](https://thevibesarepeople.com/#recipe=Moir%C3%A9) and [wave interference](https://thevibesarepeople.com/#recipe=Wave+interference) studies as reference examples. Their source is `dist/notes/techniques/techniques.js` in [the Vibes repository](https://github.com/yury-g/the-vibes-are-people); these are illustrative sketches, not full physical wave solvers.

**Exercise:** Superimpose two families of parallel lines. Change one spacing or angle at a time, then sample the result on a coarse pixel grid. Keep the original fields available for comparison.

**Observable outcome:** Separate the large pattern created by overlapping source patterns from artifacts introduced by display sampling. Show a reproducible parameter change that makes each effect stronger or weaker. Treat a new device implementation as a proposed port until it passes its own checks.

## 4. Make time a controllable input

Reuse the original gallery's Ocean, Plasma, Rain, Stars, Spiral, Life and Waveform examples; compare the Vibes [Harmonographs / Lissajous](https://thevibesarepeople.com/#recipe=Harmonographs+%2F+Lissajous) study. These examples use different state models: a periodic field, evolving particles, a cellular rule or accumulated marks.

**Exercise:** Pause an example, change a parameter, resume, and compare deterministic repeats. Deliberately reduce the sampling rate of a moving pattern. Record virtual time, update rate and display-transfer time separately.

**Observable outcome:** Identify which behavior depends on elapsed time and which depends on update count. Demonstrate that opening credits or hiding overlays does not unexpectedly reset the example. Describe apparent motion without treating persistence of vision as its sole explanation.

## 5. Interlace views and test physical optics

Develop the lenticular example as two related activities: a [conceptual screen model of view selection](https://thevibesarepeople.com/notes/lenticular/) (also runnable in [Vibes App `LENTIC`](../../projects/vibes/README.md)) and an interlaced print viewed through a physical cylindrical-lens sheet. Compare an opaque slit/barrier grid separately.

**Exercise:** Make two distinguishable views, create a pitch-test strip, calibrate the actual printer/paper/lens combination at the intended viewing distance, then align the interlaced print and lens sheet. Disable fit-to-page scaling. Record pitch, scale, orientation and alignment.

**Observable outcome:** A lens-sheet test changes views consistently across its area; misregistration produces mixed views or uneven switching. A screen slider demonstrates selection but does not establish directional optical output or stereo depth. Physical success remains unverified until the print is actually tested.

**References:** [Hess's documented lens arrangement, US1128979A](https://patents.google.com/patent/US1128979A/en); [DP Lenticular pitch guidance](https://dplenticular.com/support-service/faq/lenticular-printing/); [Triaxes calibration procedure](https://triaxes.com/docs/Pitch-test-en/Description.html). These support particular contributions and procedures, not a sole-inventor claim.

## 6. Extend the app and contribute back

Use the standalone **The Vibes Are People** OpenToy app ([`projects/vibes/`](../../projects/vibes/README.md)) and [`catalog.json`](catalog.json) as the project to extend. Begin with one technique and one supported target rather than promising every device at once. Follow [`MAINTAINER.md`](MAINTAINER.md) and [`PORTING-ROADMAP.md`](PORTING-ROADMAP.md).

**Exercise:** Add a catalog record, an algorithmically generated example, one meaningful parameter, an offline credit page and a reproducible check. Link the corresponding Vibes reference. Measure render and transfer costs separately; document the display's resolution, tone limits and available input.

**Observable outcome:** A new maintainer can build the example, navigate to its credits without internet, reproduce its output, and identify what is host-tested, target-built or physically observed. Proposed ports remain labeled. Review the source/license record and tests before publishing either resource.

## What to hand in or preserve

A small source-controlled contribution: catalog record; implementation and adapter changes; source-linked credits and reuse terms; input/parameter/time recipe; one clean generated image; checks and measured limits; one remaining question. Keep private student work, device identities and recovery images outside public commits.
