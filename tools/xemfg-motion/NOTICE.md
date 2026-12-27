# D3D12 motion input conversion

This experiment is part of OptiScaler-MFG under GPL-3.0. See [LICENSE](../../LICENSE).

The point-sampling rule and motion scale conversion follow [MFG-Unlocker v1.8.2](https://github.com/dashdogy/MFG-Unlocker/tree/1f02ce2b23b32855deae0174b1b5995e3531b483).
The references are [vk_input_copy.comp](https://github.com/dashdogy/MFG-Unlocker/blob/v1.8.2/source/native/xess/vulkan/vk_input_copy.comp),
[the Vulkan provider](https://github.com/dashdogy/MFG-Unlocker/blob/v1.8.2/source/native/xess/vulkan/vk_provider.cpp#L635-L651)
and [NgxDlssgMotionScale](https://github.com/dashdogy/MFG-Unlocker/blob/v1.8.2/source/native/xess/standalone_policy.h#L353-L368).

The upstream MIT notice follows.

MIT License

Copyright (c) 2026 Michael Robles

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
