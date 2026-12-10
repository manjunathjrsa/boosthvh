import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest

TOOLS=Path(__file__).resolve().parents[1]/'tools'
sys.path.insert(0,str(TOOLS))
import engagement_dataset as dataset

class EngagementTests(unittest.TestCase):
    def test_deduplicate_copied_session_and_keep_complete_tail(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);a=root/'a.log';b=root/'b.log'
            a.write_text('==== Session 2026-12-06 12:00:00 ====\none\n',encoding='utf-8')
            b.write_text(a.read_text()+'two\n',encoding='utf-8')
            sessions,duplicates,conflicts=dataset.canonical_sessions([a,b])
            self.assertEqual(len(sessions),1);self.assertEqual(duplicates,1);self.assertEqual(conflicts,[])
            self.assertTrue(next(iter(sessions.values()))['text'].endswith('two\n'))

    def test_conflicting_sessions_are_explicit(self):
        with tempfile.TemporaryDirectory() as directory:
            paths=[]
            for name,text in [('a','one'),('b','different')]:
                path=Path(directory)/(name+'.log');path.write_text('==== Session 2026-12-06 12:00:00 ====\n'+text+'\n');paths.append(path)
            _,_,conflicts=dataset.canonical_sessions(paths);self.assertEqual(len(conflicts),1)

    def test_sessions_never_cross_partitions(self):
        keys=[f'2026-12-{i:02} 12:00:00' for i in range(1,11)]
        split=dataset.partition(keys+keys)
        self.assertEqual(list(split.values()),['development']*6+['validation']*2+['final']*2)
        self.assertEqual(dataset.partition(keys[:2])[keys[0]],'insufficient-sessions')

    def test_angle_patterns_do_not_cross_connections(self):
        sample={'run':'run','session':1,'slot':2,'generation':1,'real':1.,'yaw':179.,'pitch':179.91}
        other=dict(sample,real=1.1,yaw=-179.)
        third=dict(sample,generation=2,real=1.2,yaw=20.)
        result=dataset.pattern_features([sample,other,third])
        self.assertEqual(result['angle_transition_samples'],1)
        self.assertEqual(result['median_abs_yaw_change'],2.)

if __name__=='__main__':unittest.main()
