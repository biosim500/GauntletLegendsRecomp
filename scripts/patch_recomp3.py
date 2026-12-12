import getpass
p='/home/'+getpass.getuser()+'/N64Recomp/src/recompilation.cpp'
s=open(p).read()
warn='''            fmt::print(stderr, "[Warn] Function {} is branching outside of the function (to 0x{:08X})\\n", func.name, branch_target);
'''
old_fail=warn+'''            // GAUNTLET_PATCH3: an unresolved branch would produce invalid C; fail so a runtime stub is emitted.
            return false;
        }'''
new=warn+'''            // GAUNTLET_PATCH3: a branch into another function's body (shared code) becomes a tail call to a static
            // function recompiled from the target address. Targets outside this section fail (runtime stub).
            {
                const auto& sec = context.sections[func.section_index];
                if (branch_target >= sec.ram_addr && branch_target < sec.ram_addr + sec.size) {
                    if (!print_func_call_by_address(branch_target, true, true)) {
                        return false;
                    }
                    print_indent();
                    generator.emit_return(context, func_index);
                    return true;
                }
            }
            return false;
        }'''
if 'branch into another function' not in s:
    if old_fail in s: s=s.replace(old_fail,new)
    else:
        old=warn+'        }'
        assert s.count(old)==1; s=s.replace(old,new)
    open(p,'w').write(s); print('patched')
