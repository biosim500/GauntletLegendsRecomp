import getpass
p='/home/'+getpass.getuser()+'/N64Recomp/src/recompilation.cpp'
s=open(p).read()
old='''    CGenerator generator{output_file};
    return recompile_function_impl(generator, context, function_index, output_file, static_funcs_out, tag_reference_relocs);
}'''
new='''    // GAUNTLET_PATCH2: buffer each function; on failure emit a runtime stub instead of aborting.
    std::ostringstream buffer;
    CGenerator generator{buffer};
    if (recompile_function_impl(generator, context, function_index, buffer, static_funcs_out, tag_reference_relocs)) {
        output_file << buffer.str();
        return true;
    }
    const auto& func = context.functions[function_index];
    fmt::print(stderr, "[Stub] {} (0x{:08X}) could not be recompiled; emitting runtime stub\\n", func.name, func.vram);
    fmt::print(output_file,
        "RECOMP_FUNC void {}(uint8_t* rdram, recomp_context* ctx) {{\\n"
        "    recomp_unrecompiled_function(\\"{}\\", 0x{:08X}u);\\n"
        "}}\\n\\n", func.name, func.name, func.vram);
    return true;
}'''
if 'GAUNTLET_PATCH2' not in s:
    assert s.count(old)==1; s=s.replace(old,new)
    s=s.replace('#include <vector>\n','#include <vector>\n#include <sstream>\n',1)
    open(p,'w').write(s); print('patched')
