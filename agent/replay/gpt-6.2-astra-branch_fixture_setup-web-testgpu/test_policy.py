import unittest

from policy import LivePolicy, historical_summary, new_kernel_fault

class GuardPolicyTests(unittest.TestCase):
    def test_old_fault_is_evidence_and_new_fault_stops(self):
        line = 'powervr GPU reset after fault'
        self.assertEqual(historical_summary([line])['latest'], [line])
        self.assertFalse(new_kernel_fault('unrelated thermal update'))
        self.assertTrue(new_kernel_fault(line))
        self.assertTrue(new_kernel_fault('apple-vxd failed to allocate 3342336 bytes'))

    def test_hevc_picture_refusal_in_journal(self):
        line = ('apple-vxd 208100000.video-codec: hevc decode: picture refused: '
                'data_byte_offset outside its slice NAL')
        self.assertEqual(historical_summary([line])['latest'], [line])
        self.assertTrue(new_kernel_fault(line))
        self.assertTrue(new_kernel_fault('APPLE-VXD: HEVC decode : picture refused'))
        for unrelated in ('other-driver: hevc decode: picture refused',
                          'apple-vxd: h264 decode: picture refused',
                          'apple-vxd: hevc decode: picture accepted',
                          'apple-vxd: ready\nother: hevc decode: picture refused'):
            with self.subTest(line=unrelated):
                self.assertFalse(new_kernel_fault(unrelated))

    def test_low_cma_and_stable_old_fault_count_allow_idle(self):
        p = LivePolicy()
        sample = dict(mem_available_kib=1400000, cma_free_kib=0, memory_psi={},gpu_faults=3)
        for sec in range(31):
            self.assertIsNone(p.check(sec,sample))
        self.assertIn('GPU', p.check(31,{**sample,'gpu_faults':4}))

    def test_pressure_and_allocator_decisions(self):
        sample = dict(mem_available_kib=130000, memory_psi={'full':{'avg10':'2'}}, cma_pools={'vxd':{'alloc_pages_fail':0}})
        p = LivePolicy()
        self.assertIsNone(p.check(0, sample))
        self.assertIsNone(p.check(2, sample))
        self.assertIn('128 MiB', p.check(3, sample))
        p = LivePolicy()
        self.assertIsNone(p.check(0, sample))
        self.assertIn('allocation',p.check(1,{**sample,'cma_pools':{'vxd':{'alloc_pages_fail':204}}}))

if __name__ == '__main__':
    unittest.main()
