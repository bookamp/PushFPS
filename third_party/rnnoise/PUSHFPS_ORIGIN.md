# RNNoise

Upstream: https://gitlab.xiph.org/xiph/rnnoise (GitHub copy https://github.com/xiph/rnnoise), taken from the copy OBS
Studio builds on Linux, `plugins/obs-filters/rnnoise` of https://github.com/obsproject/obs-studio at commit
1aa92f2402ef4ef79c867e412a57ddc2f344e276 (the original 2017 model with `rnn_reader.c`).
Licence: BSD-3-Clause; see COPYING and the header of each file.
Copyright (c) 2017 Mozilla, 2007-2017 Jean-Marc Valin, 2005-2017 Xiph.Org Foundation, 2003-2004 Mark Borgerding.

Copied unchanged (the training script and the build helper of that folder are left out). PushFPS's build
(`pushfps_rnnoise` in CMakeLists.txt) gives every name these files define a `pushfps_rnn_` prefix with compile
definitions, apart from the public `rnnoise_create`, `rnnoise_destroy`, `rnnoise_get_size`, `rnnoise_init` and
`rnnoise_process_frame`: they carry CELT's FFT, LPC and pitch code under Opus's names, and PushFPS.exe also links
the static Opus library.

| File | SHA-256 |
|---|---|
| include/rnnoise.h | 739d2144be7f121c66ccbd919a6ec7a51abd494c4d46558671c80b940728969a |
| src/_kiss_fft_guts.h | 0214dfe2aabb3b81d88fe814b8253fc2ec6da12bbbc98e08c1011a5bd60e3b29 |
| src/arch.h | 1686a3ca5817bb7d99049a1801c6ab3a7e91a5d0a6804b1c1cafb36e5eeb62f8 |
| src/celt_lpc.c | 2dfc97b9546f7b03b3cba126f897fdb7ca5e8f471657649fb5a0d4e481ba87ff |
| src/celt_lpc.h | 7729cea359579ad962c8b50d0e3b9ff9203a3e6a549040e2440e4f4722805c03 |
| src/common.h | fa6069db8f7fd18d79d5bea55cded6f9019570b2886908323270d07225c7c0ce |
| src/denoise.c | d12a93858d263f54f30961c6048a92ab5f5e8884ae4d033416b129c35a1bb747 |
| src/kiss_fft.c | b9ad10cb0a55d74df6a9e0f8bc7e932a85457baccf9029bddec1846c34ce51b6 |
| src/kiss_fft.h | ae7f295d1eebb0d19312934de91659b1e852fc8bb433402d4b3146037cb32f0a |
| src/opus_types.h | e2c1075e26567b8d57706d2f0042e36d5d440721fc3fd27a6fce9f0fc8a31557 |
| src/pitch.c | 62a14ab50a007c6f6d09c759895820aa127f41be6cdb13f4e9af060cc4a17d31 |
| src/pitch.h | f6939f0b88052506cbe7b1d6b4afd4ead41bedbab80183ec0c4672df0bfae9c2 |
| src/rnn.c | dd997af02246ad1dcf577d458369e67a88b8d44d1df43edd224a3c930ce5aeed |
| src/rnn.h | 69f64f0fa4485b37d0a5d4d481bf7a5e1dbb24db1a5eb0c44593da59a703bc91 |
| src/rnn_data.c | 7b90ed18f065a34597d80b4c00e140a7c5eb6380ef8c9c6bf265384c944ae708 |
| src/rnn_data.h | e756aad79f6f0710cd1fa4abfd9db3da693e92ac3a3a90051e2c969578452653 |
| src/rnn_reader.c | 8e6cbb1e0ecdfcf800765fc5685d4fb1d239f104b6e7be94a4b71a3d5d8f6bd1 |
| src/tansig_table.h | 835fcdf08d5b92e249fbe9ba6cdd9758688a5fdf134efb9da0e42989e8c18b8a |

Source code only. The model's weights are part of the source (`src/rnn_data.c`), so nothing is downloaded,
at build time or at run time. PushFPS builds it as the static library `pushfps_rnnoise` (CMakeLists.txt) and
uses it for the microphone's noise suppression (`include/veyra/engine/PushNoiseSuppress.h`,
`src/engine/PushNoiseSuppress.cpp`): 48 kHz, frames of 480 samples, one state per channel.
