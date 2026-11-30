import onnx
import sys
m = onnx.load(sys.argv[1])
print('Inputs:')
for i in m.graph.input:
    print(f'  {i.name}: {[d.dim_value for d in i.type.tensor_type.shape.dim]}')
print('Outputs:')
for o in m.graph.output:
    print(f'  {o.name}: {[d.dim_value for d in o.type.tensor_type.shape.dim]}')