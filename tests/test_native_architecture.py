from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]

class NativeArchitectureChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
        cls.engine_h = (ROOT / 'Source' / 'AudioEngine.h').read_text(encoding='utf-8')
        cls.engine_cpp = (ROOT / 'Source' / 'AudioEngine.cpp').read_text(encoding='utf-8')
        cls.renderer = (ROOT / 'Source' / 'MixRenderer.h').read_text(encoding='utf-8')
        cls.main_component = (ROOT / 'Source' / 'MainComponent.cpp').read_text(encoding='utf-8')

    def test_workflow_uses_node24_compatible_action_releases(self):
        workflow = (ROOT / '.github' / 'workflows' / 'windows-build.yml').read_text(encoding='utf-8')
        self.assertIn('actions/checkout@v7', workflow)
        self.assertIn('actions/setup-python@v7', workflow)
        self.assertIn('actions/upload-artifact@v7', workflow)
        self.assertRegex(workflow, r'branches:\s*\[main(?:,|\])')
        self.assertNotIn('"feature/**"', workflow)

    def test_juce_8_is_the_primary_pinned_build(self):
        self.assertIn('set(DBSTUDIO_JUCE_VERSION "8.0.18-security" CACHE STRING', self.cmake)
        self.assertIn('GIT_TAG ${DBSTUDIO_JUCE_VERSION}', self.cmake)

    def test_juce_cmake_enables_c_language_required_by_juce(self):
        self.assertRegex(self.cmake, r'project\\(dBStudio VERSION [^)]* LANGUAGES C CXX\\)')

    def test_xquic_windows_workflow_resolves_installed_nasm(self):
        workflow = (ROOT / '.github' / 'workflows' / 'xquic-windows-poc.yml').read_text(encoding='utf-8')
        self.assertIn('Get-Command nasm.exe', workflow)
        self.assertIn('\\\\NASM\\\\nasm.exe', workflow)
        self.assertIn('NASM was installed but nasm.exe could not be located', workflow)

    def test_windows_81_compatibility_is_removed_from_product(self):
        workflow = (ROOT / '.github' / 'workflows' / 'windows-build.yml').read_text(encoding='utf-8')
        roadmap = (ROOT / 'docs' / 'IMPLEMENTATION_ROADMAP.md').read_text(encoding='utf-8')
        self.assertNotIn('DBSTUDIO_WINDOWS_81_TARGET', self.cmake)
        self.assertNotIn('WINVER=0x0603', self.cmake)
        self.assertNotIn('_WIN32_WINNT=0x0603', self.cmake)
        self.assertNotIn('build-win81', workflow)
        self.assertNotIn('Legacy-Windows-8.1', workflow)
        self.assertIn('set(DBSTUDIO_JUCE_VERSION "8.0.18-security" CACHE STRING', self.cmake)
        self.assertIn('Windows 10/11', roadmap)
        self.assertIn('runs-on: windows-2022', workflow)

    def test_audio_architecture_has_32_inputs_and_16_stereo_mixes(self):
        self.assertIn('constexpr int kInputs = 32;', self.renderer)
        self.assertIn('constexpr int kMixes = 16;', self.renderer)
        self.assertIn('constexpr int kBuses = kMixes * 2;', self.renderer)
        self.assertIn('DbStudioMix::kInputs', self.engine_h)
        self.assertIn('DbStudioMix::kMixes', self.engine_h)
        self.assertIn('DbStudioMix::kBuses', self.engine_h)

    def test_aux_rendering_is_not_limited_by_physical_outputs(self):
        self.assertIn('for (int out = 0; out < numOutputs; ++out)', self.engine_cpp)
        self.assertIn('DbStudioMix::render(inputs, availableInputs, samples', self.engine_cpp)
        self.assertIn('for (int mix = 0; mix < kMixes; ++mix)', self.renderer)
        self.assertIn('BusBuffers', self.renderer)

    def test_non_finite_audio_samples_and_controls_are_sanitized(self):
        self.assertIn('std::isfinite(value)', self.engine_cpp)
        self.assertIn('std::isfinite(raw)', self.renderer)
        self.assertIn('std::isfinite(gain)', self.engine_cpp)
        self.assertIn('std::isfinite(pan)', self.engine_cpp)
        self.assertIn('std::clamp(l, -0.98f, 0.98f)', self.renderer)
        self.assertIn('std::clamp(r, -0.98f, 0.98f)', self.renderer)

    def test_network_handoff_is_bounded_and_non_blocking(self):
        self.assertIn('SpscAudioBlockQueue<kOutputChannels, kMaxBlockSize, 3>', self.engine_h)
        self.assertIn('networkQueue_.tryPush(networkChannels.data(), samples)', self.engine_cpp)
        self.assertIn('networkQueue_.tryAcquire(view)', self.engine_cpp)
        self.assertIn('SpscAudioQueue', self.cmake)
        workflow = (ROOT / '.github' / 'workflows' / 'windows-build.yml').read_text(encoding='utf-8')
        self.assertIn('dBStudioQueueTests', workflow)
        self.assertIn('runs-on: windows-2022', workflow)
        self.assertIn('python -m unittest tests/test_native_architecture.py -v', workflow)
        self.assertIn('python -m unittest tests/test_core.py -v', workflow)
        self.assertNotIn('needs:', workflow)
        self.assertNotIn('python-virtual-lab:', workflow)
        self.assertIn('cancel-in-progress: true', workflow)
        ordered_steps = [
            'Verify native architecture before compilation',
            'Run virtual-lab unit tests',
            'Run virtual audio lab',
            'Configure JUCE native application and core tests',
            'Build core verification tests',
            'Run core verification tests before application compilation',
            'Compile native application',
            'Upload native application',
        ]
        positions = [workflow.index(step) for step in ordered_steps]
        self.assertEqual(positions, sorted(positions))

    def test_channel_controls_are_attached_to_a_sized_grid_container(self):
        self.assertIn('channelViewport_.setViewedComponent(&channelGrid_, false);', self.main_component)
        self.assertIn('channelGrid_.setSize(gridWidth, rows * (cellHeight + cellGap));', self.main_component)
        self.assertIn('gridWidth / 220', self.main_component)
        self.assertIn('channelGrid_.getLocalBounds()', self.main_component)

    def test_asio_is_disabled_without_confirmed_steinberg_license(self):
        self.assertIn('option(DBSTUDIO_ENABLE_ASIO', self.cmake)
        self.assertIn('JUCE_ASIO=$<BOOL:${DBSTUDIO_ENABLE_ASIO}>', self.cmake)
        self.assertIn('JUCE_ASIO_USE_EXTERNAL_SDK=0', self.cmake)
        self.assertIn('ASIO distribution is disabled until the applicable Steinberg license is confirmed', self.cmake)
        self.assertIn('DBSTUDIO_ENABLE_ASIO=OFF', (ROOT / '.github' / 'workflows' / 'windows-build.yml').read_text(encoding='utf-8'))

    def test_updater_is_packaged_and_hash_verified(self):
        updater = (ROOT / 'scripts' / 'update-dbstudio.ps1').read_text(encoding='utf-8')
        self.assertIn('releases/latest', updater)
        self.assertIn('Get-FileHash -Algorithm SHA256', updater)
        self.assertIn('ZipFile]::ExtractToDirectory', updater)
        self.assertIn('Move-Item -LiteralPath $exePath -Destination $backup', updater)
        self.assertIn('Move-Item -LiteralPath $backup -Destination $exePath', updater)
        self.assertIn('update-dbstudio.ps1', self.cmake)
        self.assertIn('updateButton_', self.main_component)

    def test_audio_packet_codec_is_bounded_and_has_dedicated_ctest(self):
        codec = (ROOT / 'Source' / 'AudioPacketCodec.h').read_text(encoding='utf-8')
        self.assertRegex(codec, r'kMaxDatagramBytes\s*=\s*1200')
        self.assertRegex(codec, r'kMaxFramesPerPacket[ ]*=[ ]*128')
        self.assertRegex(codec, r'kHeaderBytes[ ]*=[ ]*48')
        self.assertIn('encodeAudioPacket', codec)
        self.assertIn('decodeAudioPacket', codec)
        self.assertIn('nonFiniteSample', codec)
        self.assertIn('add_executable(dBStudioPacketTests tests/test_audio_packet_codec.cpp)', self.cmake)
        self.assertIn('add_test(NAME AudioPacketCodec COMMAND dBStudioPacketTests)', self.cmake)
        workflow = (ROOT / '.github' / 'workflows' / 'windows-build.yml').read_text(encoding='utf-8')
        self.assertIn('dBStudioPacketTests', workflow)

    def test_product_requirements_are_documented_not_misrepresented_as_complete(self):
        spec = (ROOT / 'docs' / 'DEVICE_HISTORY_AND_DBS_FORMAT.md').read_text(encoding='utf-8')
        self.assertIn('Connection History', spec)
        self.assertIn('.dBs', spec)
        self.assertIn('multitrack recording', spec.lower())
        self.assertIn('does not claim these features are implemented yet', spec.lower())

if __name__ == '__main__':
    unittest.main(verbosity=2)
