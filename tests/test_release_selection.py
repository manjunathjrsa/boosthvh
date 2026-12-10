from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from select_release_defaults import select

class SelectionTests(unittest.TestCase):
    def test_missing_evidence_retains_baseline(self):
        result=select({}, {}, {})
        self.assertTrue(all(v==0 for v in result['modes'].values()));self.assertFalse(result['awaiting_confirmation'])
    def test_counterfactual_cannot_certify_native_head_accuracy(self):
        result=select({'kind':'same-timing-path-counterfactual','all_gates_passed':True},{'status':'complete','authoritative_fixtures':32},{'kind':'synthetic'})
        self.assertTrue(all(v==0 for v in result['modes'].values()))
    def test_independent_components_and_genuine_pass(self):
        result=select({'kind':'full-native-shot-comparison','baseline':'r12.9.9','all_gates_passed':True},
            {'status':'complete','authoritative_fixtures':32},{'kind':'server-reference-policy-comparison','prefix_all_gates_passed':True,'hybrid_all_gates_passed':False})
        self.assertEqual(result['modes'],{'Prediction_Model_Mode':2,'AA_Model_Prefix_Mode':2,'AA_Adaptation_Mode':0})
    def test_incomplete_native_run_cannot_promote_hybrid(self):
        result=select({}, {'status':'unavailable','authoritative_fixtures':31},
            {'kind':'server-reference-policy-comparison','hybrid_all_gates_passed':True})
        self.assertEqual(result['modes']['AA_Adaptation_Mode'],0)
if __name__=='__main__':unittest.main()
