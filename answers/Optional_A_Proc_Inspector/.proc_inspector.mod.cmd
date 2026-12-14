savedcmd_proc_inspector.mod := printf '%s\n'   proc_inspector.o | awk '!x[$$0]++ { print("./"$$0) }' > proc_inspector.mod
