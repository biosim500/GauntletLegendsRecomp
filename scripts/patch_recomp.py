p='/home/'+__import__('getpass').getuser()+'/N64Recomp/src/recompilation.cpp'
s=open(p).read()
if 'GAUNTLET_PATCH' not in s:
    anchor='    N64Recomp::RelocType reloc_type = N64Recomp::RelocType::R_MIPS_NONE;\n'
    add='''    // GAUNTLET_PATCH: single-threaded CPU semantics for cache/sync/ll/sc.
    bool gauntlet_sc_fixup = false;
    if (instr_id == InstrId::cpu_cache || instr_id == InstrId::cpu_sync) {
        instr_id = InstrId::cpu_nop;
    } else if (instr_id == InstrId::cpu_ll) {
        instr_id = InstrId::cpu_lw;
    } else if (instr_id == InstrId::cpu_sc) {
        instr_id = InstrId::cpu_sw;
        gauntlet_sc_fixup = true;
    }

'''
    assert s.count(anchor)==1; s=s.replace(anchor,add+anchor)
    a2='''    if (!handled) {
        fmt::print(stderr, "Unhandled instruction: {}\\n", instr.getOpcodeName());
        return false;
    }
'''
    assert s.count(a2)==1
    s=s.replace(a2,a2+'''
    if (gauntlet_sc_fixup && (int)instr.GetO32_rt() != 0) {
        print_indent();
        fmt::print(output_file, "ctx->r{} = 1;\\n", (int)instr.GetO32_rt());
    }
''')
    open(p,'w').write(s); print('patched')
