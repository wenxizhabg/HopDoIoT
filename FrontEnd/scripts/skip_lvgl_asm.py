Import("env")

def skip_lvgl_asm(env, node):
    # File .S cua LVGL chi chua code ARM (Helium/NEON), khong dung cho RISC-V
    if "lvgl" in node.get_path():
        print("Bo qua:", node.get_path())
        return None
    return node

env.AddBuildMiddleware(skip_lvgl_asm, "*.S")