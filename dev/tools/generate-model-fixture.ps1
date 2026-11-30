# Minimal deterministic ONNX Identity fixture (protobuf wire format), no Python.
$ErrorActionPreference='Stop'
function Field([byte]$tag,[byte[]]$payload) {
    if($payload.Length -gt 127) { throw 'Fixture encoder only supports short fields.' }
    return [byte[]](@($tag,[byte]$payload.Length)+$payload)
}
function TextField([byte]$tag,[string]$value) { return Field $tag ([Text.Encoding]::UTF8.GetBytes($value)) }
# Tensor float32[1,3].
$shape=[byte[]]((Field 10 ([byte[]](8,1)))+(Field 10 ([byte[]](8,3))))
$tensor=[byte[]](@(8,1)+(Field 18 $shape))
$type=Field 10 $tensor
$inputValue=[byte[]]((TextField 10 'x')+(Field 18 $type))
$outputValue=[byte[]]((TextField 10 'y')+(Field 18 $type))
$node=[byte[]]((TextField 10 'x')+(TextField 18 'y')+(TextField 34 'Identity'))
$graph=[byte[]]((Field 10 $node)+(TextField 18 'identity')+(Field 90 $inputValue)+(Field 98 $outputValue))
$model=[byte[]](@(8,8)+(Field 58 $graph)+(Field 66 ([byte[]](16,13))))
[IO.File]::WriteAllBytes((Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'src/assets/identity.onnx'),$model)
