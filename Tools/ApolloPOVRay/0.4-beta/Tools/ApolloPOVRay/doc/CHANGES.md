# ApolloPOVRay: changes to POV-Ray 3.6.1

This is an **unofficial** version of POV-Ray 3.6.1 for the Apollo V4 (68080),
made by the Apollo Team. It is not supported by the POV-Ray Team. The first
commit of the repository is the untouched official source; everything after it
is ours. The licence is POV-Ray's own (`doc/source-license.txt`); its clause
3.5 asks for this list.

## Changed files

| File | Change |
|---|---|
| `source/polysolv.cpp` | Divides that decide a root are corrected; one divide for a row of coefficients; quartics evaluated side by side; signs tested with integers |
| `source/planes.cpp`, `source/spheres.cpp`, `source/quadrics.cpp` | Limits tested with integers (`ap_sgl()`) |
| `source/matrices.cpp` | Points and directions transformed with the three rows side by side |
| `source/bbox.cpp` | The three slabs of a bounding box side by side, limits compared as integers; the queue moves a hole instead of swapping |
| `source/isosurf.cpp` | Corrected divides for ray lengths |
| `source/texture.cpp` | Noise and DNoise: the same sums, several at a time |
| `source/vector.h` | `VNormalize`, `VNormalizeEq` use `ap_rsqrt()`; the inverse scale functions use `ap_frecip()` |
| `source/fnpovfpu.cpp` | The function tables point to the `ap_` functions |
| `unix/unix.cpp`, `unix/config.h` | Amiga paths (`PROGDIR:`, `T:`), the picture window, Ctrl-C, a return code after an error (10) or a stop (5); all behind `APOLLO_AMIGA` |
| `source/frontend/defaultrenderfrontend.cpp`, `source/base/processoptions.cpp` | Console text and errors in the options can go to the MUI front end |
| `source/base/povmscpp.cpp` | Bug fix: every render threw and caught an exception when it started and ended |
| `source/renderio.cpp` | Amiga paths: every picture went to the current drawer, whatever drawer was asked for |
| `source/frame.h` | `HUGE_VAL` is always POV-Ray's own 1.0e+17, never infinity |
| `source/bezier.cpp` | Bug fix: copying a bicubic patch wrote 3 values into 2-value entries |

## Added files

| File | What |
|---|---|
| `apollo/build.py`, `link.sh`, `conf.h`, `stack.c`, `tiffvers.h`, `tif_fax3sm.c` | The build with ApolloCrossDev |
| `apollo/order.ld` | The order of the busy functions in the program, against clashes in the instruction cache; it changes no source |
| `apollo/math/povmath.h` | Accurate square root, divide, floor, ceil, fmod; force-included in every POV-Ray source file, where it replaces the C maths calls |
| `apollo/math/povmath.c` | Power, scaling and the hyperbolic functions |
| `apollo/math/fdlibm/` | Sun's fdlibm for sine, exponent, logarithm and the like. Its divides that decide a result use `AP_DIV` |
| `apollo/amiga/` | Picture window, Ctrl-C and the messages to the front end |
| `apollo/gui/` | ApolloPOVRay, the MUI front end: a separate program that starts `povray` |
| `apollo/dist.sh`, `apollo/dist/` | Puts the drawer for the V4 together, with readme, icon (`icon.pov`) and the source |
