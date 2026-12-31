ApolloPOVRay 0.4
================

POV-Ray 3.6.1, the ray tracer, for the Apollo V4 (68080), with a MUI window.

This is an UNOFFICIAL version of POV-Ray, made by the Apollo Team. The
POV-Ray Team does not support it and is not responsible for it. Report
problems to the Apollo Team, not to the POV-Ray Team.

Starting
--------
Double-click ApolloPOVRay, choose a scene from the "scenes" drawer and press
Render. The picture is saved beside the scene, unless you fill in "Save as".
Skyvase (scenes/advanced/skyvase.pov) takes about a minute at 320x240;
other scenes can take hours. For a quick look use a small size, a lower
Quality and no "Smooth edges".

In a shell, from this drawer:

  povray +Iscenes/objects/blob.pov +ORAM:blob.png +W320 +H240

The return code is 0 when all went well, 5 after a stop (Ctrl-C) and 10
after an error.

This is a beta. Tested on core 13067 with ApolloOS R10. Keep the files in
this drawer together: the program looks for "include" beside itself.

In this drawer
--------------
  ApolloPOVRay        the MUI window; it starts povray
  povray, povray.ini  the renderer and its default settings
  include, scenes     POV-Ray's own include files and example scenes
  doc                 the manual (doc/html), the licences and CHANGES.md
  source              the full source code of this version

Licence
-------
POV-Ray is (C) Persistence of Vision Raytracer Pty. Ltd. and may be used
under the POV-Ray licence, doc/povlegal.doc. For passing it on, see
doc/distribution-license.txt and doc/source-license.txt. In short: pass this
drawer on complete, with the source, and ask no money beyond the cost of
copying. All our changes are listed in doc/CHANGES.md. The original POV-Ray
is available without charge from www.povray.org, also in newer versions.
