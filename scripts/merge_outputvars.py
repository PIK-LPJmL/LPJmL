import re
import sys

if len(sys.argv)!=4:
    print('Usage: merge_outputvars.py master_path wiemip_path out_path')
    sys.exit(2)

master_path, wiemip_path, out_path = sys.argv[1:4]

with open(master_path,'r',encoding='utf-8') as f:
    master=f.read()
with open(wiemip_path,'r',encoding='utf-8') as f:
    wiemip=f.read()

# extract header (up to first '[') and footer (from last ']' inclusive)
m_start = master.find('[')
m_end = master.rfind(']')
W_start = wiemip.find('[')
W_end = wiemip.rfind(']')
if m_start==-1 or m_end==-1 or W_start==-1 or W_end==-1:
    print('Could not find array brackets in one of the files')
    sys.exit(3)

master_objs_text = master[m_start+1:m_end]
wiemip_objs_text = wiemip[W_start+1:W_end]

# find object blocks
obj_re = re.compile(r'\{.*?\}(?=\s*,|\s*$)', re.DOTALL)
master_objs = obj_re.findall(master_objs_text)
wiemip_objs = obj_re.findall(wiemip_objs_text)

def get_name(obj_text):
    m = re.search(r'"name"\s*:\s*"([^"]+)"', obj_text)
    return m.group(1) if m else None

wiemip_map = {get_name(o): o for o in wiemip_objs if get_name(o)}

# Build merged list: iterate master order, but prefer WIEMIP object if name exists
merged_objs = []
for o in master_objs:
    n = get_name(o)
    if n in wiemip_map:
        merged_objs.append(wiemip_map[n].strip())
    else:
        merged_objs.append(o.strip())

# Also include any WIEMIP objects that were not in master (append at end)
master_names = {get_name(o) for o in master_objs if get_name(o)}
for o in wiemip_objs:
    n = get_name(o)
    if n and n not in master_names:
        merged_objs.append(o.strip())

# Compose output keeping WIEMIP header and footer
header = wiemip[:W_start]
footer = wiemip[W_end+1:]

out = header + '[\n'
for i,o in enumerate(merged_objs):
    sep = ',' if i < len(merged_objs)-1 else ''
    out += '  ' + o.replace('\n','\n  ') + sep + '\n'
out += ']' + footer

with open(out_path,'w',encoding='utf-8') as f:
    f.write(out)

print('Merged written to', out_path)
