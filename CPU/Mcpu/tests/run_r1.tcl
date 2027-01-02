# Run with Vivado 2018.3 from a short, writable working directory.
set tests [file dirname [file normalize [info script]]]
set mcpu [file dirname $tests]
set work [file normalize [file join [pwd] r1_[pid]_[clock seconds]]]
set src Loongarch32_Lite.srcs
file mkdir $work/$src/sources_1 $work/tests $work/Loongarch32_Lite.ip_user_files
file copy $mcpu/Loongarch32_Lite.xpr $work
file copy $mcpu/$src/sources_1/new $work/$src/sources_1
file copy $mcpu/$src/sim_1 $work/$src
file copy $tests/wlj_r1_inst.coe $work/tests
# Use the IP definitions, never the pre-generated memory image from the template.
foreach name {inst_rom clkdiv data_ram} {
    set ip $src/sources_1/ip/$name
    file mkdir $work/$ip
    file copy $mcpu/$ip/$name.xci $work/$ip
}

open_project $work/Loongarch32_Lite.xpr
set_property source_mgmt_mode None [current_project]
set_property include_dirs [list $work/$src/sources_1/new] [get_filesets sim_1]
add_files -fileset sim_1 -norecurse $tests/tb_r1.sv
set_property top tb_r1 [get_filesets sim_1]
set_property xsim.simulate.runtime 0ns [get_filesets sim_1]
generate_target simulation [get_ips {clkdiv inst_rom}]
launch_simulation -simset sim_1 -mode behavioral
run 30 us
close_sim
close_project

set fp [open $tests/wlj_r1.expected r]
set expected [string trim [read $fp]]
close $fp
set fp [open $work/Loongarch32_Lite.sim/sim_1/behav/xsim/r1.trace r]
set actual [string trim [read $fp]]
close $fp
if {$actual ne "$expected\n$expected\nDONE"} {
    error "R1 failure: expected two full TEMU traces and DONE, got:\n$actual"
}
puts "R1 PASS: two TEMU traces match, interrupted boot flushed ($work)"
