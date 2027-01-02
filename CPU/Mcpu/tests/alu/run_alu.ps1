param([string]$Work = 'D:\Temp')
$ErrorActionPreference = 'Stop'
$rtl = (Resolve-Path "$PSScriptRoot/../../Loongarch32_Lite.srcs/sources_1/new").Path
$run = New-Item -ItemType Directory -Path (Join-Path $Work ("alu-" + [guid]::NewGuid().ToString("N").Substring(0,8)))
Write-Output "ALU results: $($run.FullName)"
Push-Location $run.FullName
try {
    $sources = (Get-ChildItem -Path "$rtl/*.sv").FullName
    xvlog -sv -i $rtl @sources "$PSScriptRoot/ALU_32bits_tb.sv" "$PSScriptRoot/tb_alu.sv"
    if ($LASTEXITCODE) { throw 'xvlog failed' }

    Copy-Item "$PSScriptRoot/alu_test_vectors.txt" .
    xelab ALU_32bits_tb -s lab1
    if ($LASTEXITCODE) { throw 'ALU elaboration failed' }
    xsim lab1 -runall -log lab1.log
    if ($LASTEXITCODE -or !(Select-String -Path lab1.log -SimpleMatch 'ALL TESTS PASSED  (118/118)' -Quiet)) {
        throw 'Lab 1 vectors failed'
    }

    xelab tb_alu -s pipeline
    if ($LASTEXITCODE) { throw 'CPU elaboration failed' }
    foreach ($test in 't1','t2') {
        Copy-Item "$PSScriptRoot/$($test)_inst.coe" inst.coe
        Copy-Item "$PSScriptRoot/$test.expected" expected.txt
        xsim pipeline -runall -log "$test.log"
        if ($LASTEXITCODE -or !(Select-String -Path "$test.log" -Pattern '^ALU PASS:' -Quiet)) {
            throw "$test failed. Check $($run.FullName)/$test.log"
        }
        Move-Item wb.trace "$test.trace"
        Move-Item forwarding.vcd "$test.vcd"
    }
} finally {
    Pop-Location
}
