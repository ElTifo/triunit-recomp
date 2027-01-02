"""Synthetic counterexamples for the read-only service checks."""
import unittest
from unittest.mock import patch
import sys
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))

from tools.oracle import mk1_oracle


class ServiceEvidence(unittest.TestCase):
    def test_coin_audits_keep_instruction_boundaries_near_irq(self):
        from tools.mk1 import generate
        sites=(0xffe13c10,0xffe1a310,0xffe2a930)
        graph,unsupported=generate.emit_graph({pc:(16,'NOP',0) for pc in sites},True)
        self.assertFalse(unsupported)
        for pc in sites:
            with self.subTest(pc=hex(pc)):
                call=next(line for line in graph.splitlines() if f'native_block({pc:#x})' in line)
                self.assertIn(f'irq.CanRunIrqFree(block_cycles({pc:#x}))',call)
                self.assertNotIn('secrets',call)
                self.assertIn(f'pre({pc:#x}); instruction_next=',graph.split(call,1)[1])

    @patch('tools.mk1.generate.table',return_value=[0xff810000])
    def test_resume_exchange_and_native_transfer_count(self,table):
        start='MK1_FILL FFC99C20 1 0 0 30001 800 8'
        resume='MK1_FILL FFC99C20 4 2000000 0 30001 800 8'
        end='MK1_FILL FFC99C30 C 0 30000 30001 800 8'
        exchange='MK1_EXCHANGE FFE1C730 FF810000'
        log='\n'.join((start,resume,end,exchange))
        self.assertEqual(mk1_oracle.service_evidence(log,3)['matching_shift_stores'],3)
        for bad,count in ((log,2),(log.replace(resume,''),3),(log.replace(end,''),3),
                          (log.replace('2000000','0'),3),(log.replace('800 8','0 8'),3),
                          (log.replace('FF810000','FF810010'),3),(log.replace('FFE1C730','FFE1C740'),3)):
            with self.assertRaises(ValueError):
                mk1_oracle.service_evidence(bad,count)


if __name__=='__main__':
    unittest.main()
