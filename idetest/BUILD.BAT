@echo off
rem Builds IDETEST.EXE with Open Watcom: the shared probes (..\common\probe.c) as a second object, large model.
rem -zt256 puts idetest.c's arrays over 256 bytes in their own far segments, so DGROUP
rem (near data and the stack) stays under 64 KB; its buffers are all used through far pointers.
wcc -bt=dos -ml -0 -os -wx -q -dPROBE_LIB -fo=probelib.obj ..\common\probe.c
if errorlevel 1 goto end
wcl -bt=dos -ml -0 -os -wx -q -zt256 -k8192 idetest.c probelib.obj
:end
