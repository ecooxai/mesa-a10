# iPad A10 task continuation — 28 November 2026

## Stop and handoff state

The requested five-hour task ends at12:55UTC. New functional/performance runs were frozen at12:36UTC. Do not restart an unfinished test automatically. Read the final independent report before choosing a new iteration:
[Hardware acceptance](qa/gpt-6.2-astra-ipad_final_report_evaluation-web-hardware-acceptance.md).

Main branch: gpt-6.2-astra-ultra-chromewebgpufix-20261128, initial056e9813; source setupfeece321, DTDfixe0eb2f94, monitor a0d0eb04. This final handoff commit adds documentation and replay inputs. The two pre-existing src/imagination/vulkan/*.bak-20261125-pre-omnibox files remain untouched and untracked. Existing worktrees are retained. Nothing was pushed upstream.

Final strict full-quality Aquarium:4.219925994FPS,255native frames/60.4276s, original10k fish/1024square/all8options, all88image wrappers loaded,36models/28scenes. Final GPU286701 mapped V2 SHA39a9b5c3335fdf7f7da1b37063c822e19152216f0af28235cd6b9f5dcb5a1783, built from3a64d88cf7aa87a3085058696e65487bcbd42b72 (parentf9a3eceed onR62). Nine sampler/material, five varying, one projected regression passed hardware readback. The15FPS target failed. Earlier incomplete-assets/reduced-quality results do not demonstrate a speedup. FinalV2 native CTS extension did not run.

Earlier R62 historical-profile67selected CTS cases yielded64Pass/3NotSupported across recorded invocations; awake XCB7/7. Stock installedcompute lostthedevice. Host fresh configuredMesa35/35 afterDTDrepair, notwholeVulkanconformance. vkmark stock1413vsR621419 are single comparisons, not a demonstrated gain. Native Dawn WebGPU adapter remained rejected by requiredcompressedformat capabilities.

Clean private Chromium156/R62/VA-V3 media results:1080p60H2643588decoded/2drops in60.0167s with0.3978CPUcore;1080p30HEVC1738decoded/47drops in60.0315s. HardwareVXD and correct continuous-forward active-KMS pixels proven forboth. HEVC full-runCPUaccounting failed consistency; lowCPU remainsunverified. Pausedseek/scanout timing andtightCMA remainopen. Nativehardwaredownloadcontrols werepre-backedDMABUF, notMMAP. No finalmatchedV1 asynchronous timedcomparison.

## Last reachable device state

The final GPU browser wasclosed withfive-second kernelguard, noexplicitfault/hang/reset. A subsequent briefV3 HEVC CPUdiscriminator completed16splay/3sdrain/15spause. Last confirmedtabletCDP response:12:27:40.024UTC, browserPID287225, samplerPID287426. Then192.168.1.7:22SSHtimedout andCDPtunnelrefusedconnections. Causeunknown: no kernel/boot evidence distinguishesnetwork loss fromdevice failure. Both heldRubySSHcommandchains cancelledexit130; noqueuedhardwarelaunch remains. Native extension neverstarted. Lastcontrolbrowserclose andtemporarydisplayrestoration areUNCONFIRMED. The completed independentCPUrawfile is stillontablet at results/debian-vaapi-v3-cpu-control/cpu-independent.jsonl.

Upon reachability, retrieveexistinglogs andkernel/bootstate beforefurtherwork; closeonlytask-ownedbrowserprocesses, stopownedCMAmonitor ifstillrunning, keepownedtraceinstanceoff, restoretablet xset s300 0. Do notreboot, resetGPU orrestartAurora/Xorg onthisevidence. The originalXorg/Aurora andotherapps wereoutside scope.

## Source, release and replay paths

Ruby rawroot:/mnt/p3/project/ipadlinux/webgpu/test-artifacts/gpt-6.2-astra-ipad_authorized_executor-wtruby-20261128.
Tabletroot:/home/tablet/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128.
FinalGPUraw:results/aquarium-fs-route-v2-httpwarm2 (source-sidegraphics-final/device).
Cleanmedia:results/debian-vaapi-v3-h264-timed anddebian-vaapi-v3-hevc-clean.
PrivateGPUworktree:Rubyrawroot/wsi-diag/src, branchgpt-6.2-astra-ultra-ipad_geometry_final_iteration-chromewebgpufix. Despitehistoricaldirectoryname, final3a64d88c containsONLYcurrent-pass+metadata fixesonR62, noWSItiming orCSBgrowth.
PrivateVArepo:Rubyrawroot/vaapi-fix/libva-v4l2_request-cac6ece0e23ac1f944dd3af266680aff0c3184df, branchgpt-6.2-astra-ultra-ipad_vaapi_producer_sync_fix-chromewebgpufix. FunctionalV1=6660c2f, V3=4aef5760; finaldocumentation603fe83. Systemdriver/browserpackagesunchanged.

[Replay source](replay/gpt-6.2-astra-ipad_authorized_executor-web-launch.sh), [25-value profile](replay/gpt-6.2-astra-ipad_authorized_executor-r62-profile.env), [exact patch/parent manifest](replay/source-manifest.json). Newlauncherwas syntax/static-reviewed, NOTre-run/copiedontablet afterconnectionloss. Media defaultsR62+V3; V2isexplicitAquarium-onlyopt-in. ConvenienceMP4page launch differsfromthe originaltimedharness; measureopensverifiedplayerforCDPrunner. ThewrapperpinsDSO/profilehashes, checksICDpath, clearsinheritedtrace/selectorvariables, andusesanisolatedtabletprofile. Rollbackisclosingthetaskbrowser; no globalinstallation occurred.

RawCPU/RAM/GPU sampling is1Hz;GPUfrequency/jobs proveactivity, notcalibratedbusypercentage. SummedRSSduplicates sharedpages. Compareexactsource/runtime/profiles/cache policies andactualKMSframes. EverynewtestrequiresafreshindependenttestreviewerandoneGPUworkloadatatime.
