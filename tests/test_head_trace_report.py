from pathlib import Path
import json
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from head_trace_report import read

class TraceTests(unittest.TestCase):
    def fixture(self):
        base={'version':2,'run':'abc','session':1,'serial':3,'target':2,'epoch':4,'revision':5}
        ray=dict(base,boxes=2,eye=[0,0,0],ray=[1,0,0],range=100,provenance='captured-client-record')
        head=dict(base,box=0,group=1,min=[-1,-1,-1],max=[1,1,1],matrix=[1,0,0,10,0,1,0,0,0,0,1,0])
        chest=dict(head,box=1,group=2,matrix=[1,0,0,5,0,1,0,0,0,0,1,0])
        return ray,head,chest
    def test_body_can_occlude_head(self):
        ray,head,chest=self.fixture();text='\n'.join(['HEAD BOX JSON -> '+json.dumps(x) for x in [head,chest]]+['HEAD RAY JSON -> '+json.dumps(ray)])
        result=read(text);self.assertEqual(result['replayed'],1);self.assertEqual(result['results'][0]['first_hit']['group'],2)
    def test_sheared_box_cannot_supply_a_hit_verdict(self):
        ray, head, chest = self.fixture()
        chest['matrix'][1] = 0.5
        text = '\n'.join(['HEAD BOX JSON -> ' + json.dumps(box) for box in (head, chest)]
                         + ['HEAD RAY JSON -> ' + json.dumps(ray)])
        result = read(text)
        self.assertEqual(result['replayed'], 0)
        self.assertEqual(result['invalid'], 1)
        self.assertEqual(result['results'], [])
    def test_missing_box_stays_unknown(self):
        ray,head,_=self.fixture();result=read('HEAD BOX JSON -> '+json.dumps(head)+'\nHEAD RAY JSON -> '+json.dumps(ray))
        self.assertEqual(result['replayed'],0);self.assertEqual(result['incomplete'],1)
    def test_wrong_epoch_cannot_complete_geometry(self):
        ray,head,chest=self.fixture();chest['epoch']=6
        result=read('\n'.join('HEAD BOX JSON -> '+json.dumps(x) for x in [head,chest])+'\nHEAD RAY JSON -> '+json.dumps(ray))
        self.assertEqual(result['replayed'],0)
    def test_truncated_record_rejected(self):self.assertEqual(read('HEAD RAY JSON -> {')['invalid'],1)
if __name__=='__main__':unittest.main()
