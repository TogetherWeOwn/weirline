from pathlib import Path
import json
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from fieldnotes import combine, extract, read_native, read_report, save, summarize, validate

HEADER = dict(v=1, run='c'*32, build='d'*64, layout='6311db73', pace=0, watch=1)


def step(ms, n=1027, e=-92, f=1, wall=12, mark=0):
    return [0, ms, n, e, f, 0, 0, 0, 2500, 0, 100, 0, 1, 0, wall,
            1062 if wall > 0 else 0, e if wall > 0 else 0, mark]


def packet(seq=0, rows=None, notes=None, done=1):
    return dict(v=1, run=HEADER['run'], seq=seq, rows=[step(0)] if rows is None else rows,
                notes=notes or [], done=done)


def blocks(rows):
    return summarize(combine(HEADER, [packet(rows=rows)], 'owner'))['blocks']


class FieldNotes(unittest.TestCase):
    def test_map_reflects_the_tank_and_sack_positions_at_the_time_of_play(self):
        from route_view import render
        from fieldnotes import LAYOUT
        old = combine(HEADER, [packet()], 'script')
        new = dict(old, layout=LAYOUT)
        original = render(old, summarize(old))
        revised = render(new, summarize(new))
        self.assertIn('[-213.1,676.3,238.0,346.0,108.0,0.0]', original)
        self.assertIn('[-1044.01,221.32,46.0,71.0,54.0,-11.0]', original)
        self.assertIn('[-237.1,676.3,258.0,210.0,190.0,0.0]', revised)
        self.assertIn('[-1105.55,188.6,46.0,71.0,54.0,-11.0]', revised)
        self.assertNotIn('[-213.1,676.3', revised)
        for invalid in ['../../site', '44444444', []]:
            with self.assertRaises(ValueError):
                validate(dict(old, layout=invalid))

    def test_shot_labels_use_the_actual_bank_and_ignore_misses(self):
        from fieldnotes import LAYOUT
        from route_view import render
        impacts = [(-432, -313, 1), (0, -310, 1), (459, -310, 1), (0, -310, 0),
                   (-439, -310, 1), (-434, -313, 1), (-428, -314, 1)]
        rows = [step(0)] + [[2, ms, 5, 1, 0, n, -92, n, e, 2, blocked, 2]
                            for ms, (n, e, blocked) in enumerate(impacts, 1)]
        for layout in (HEADER['layout'], LAYOUT):
            record = combine(dict(HEADER, layout=layout), [packet(rows=rows)], 'script')
            html = render(record, summarize(record))
            data = json.loads(html.split('id="packet">')[1].split('</script>')[0])
            self.assertEqual(data['banks'], {'1':'supplies', '2':'sandbags', '3':'pipes',
                                             '5':'cover', '6':'supplies', '7':'supplies'})

    def test_operator_report_keeps_the_assigned_cohort_and_feedback(self):
        comment = [120, 0, 0, "I thought the path was open. 🐾"]
        rows = [packet(done=0), packet(1, [step(120, mark=1)], [comment, [120, 1, 4, '']])]
        export = [dict(cohort='guest', seq=p['seq'], done=p['done'],
                       body=json.dumps({k: p[k] for k in ('rows', 'notes', 'done')}),
                       **{k: v for k, v in HEADER.items() if k != 'v'}) for p in rows]
        self.assertEqual(read_report(export), combine(HEADER, rows, 'guest'))
        self.assertFalse(read_report(export[:1])['complete'])
        for diff in (dict(cohort='script'), dict(watch=True), dict(unknown=0),
                     dict(run='e'*32), dict(seq=0), dict(seq=2), dict(done=0), dict(body='[]'),
                     dict(body=json.dumps(dict(rows=[], notes=[], done=1, cohort='guest')))):
            with self.assertRaises(ValueError):
                read_report([export[0], dict(export[1], **diff)])

    def test_requires_contact_and_intent_then_measured_retreat(self):
        approach = [step(t, mark=int(t == 300)) for t in range(0, 501, 100)]
        reverse = [step(600, 1000, f=-1, wall=-1), step(700, 971, f=-1, wall=-1)]
        record = combine(HEADER, [packet(rows=approach + reverse)], 'owner')
        report = summarize(record)
        self.assertEqual(report['marks'], [300])
        self.assertEqual(report['blocks'], [
            dict(start=0, end=500, wall=12, north=1027, east=-92,
                 contact=[1062,-92], backed_away=700)])
        for way_out in ([], reverse[:1], [step(600, 960, f=0, wall=-1)],
                        [step(950, 960, f=-1, wall=-1)]):
            self.assertIsNone(blocks(approach + way_out)[0]['backed_away'])

    def test_standing_turning_sliding_or_lost_samples_are_not_stalls(self):
        times = range(0, 501, 100)
        for route in ([step(t,f=0) for t in times], [step(t,wall=-1) for t in times],
                      [step(t,e=t) for t in times], [step(t,f=1 if t<300 else -1) for t in times],
                      [step(t,wall=12 if t<300 else 3) for t in times],
                      [step(t) for t in (0,100,200,600,700)]):
            self.assertEqual(blocks(route), [])

    def test_old_log_has_no_movement_and_parser_keeps_no_machine_details(self):
        lines = ['LogTemp: Display: WL order player=8 action=0 seen=0 x=12 y=3 result=1']
        with self.assertRaises(ValueError):
            extract(lines,HEADER['build'],HEADER['run'])
        lines = ['LogTemp: Display: WLP1 start 6311db73 1 0 1\n', 'Private path',
                 'LogTemp: Display: WLP1 step '+' '.join(map(str,step(300)[1:])),
                 *lines, 'LogTemp: Display: WL crossing seq=8 kind=5 source=8 struck=-1 from=0,0 to=512,64 surface=1 cover=1 remaining=2']
        record = extract(lines,HEADER['build'],HEADER['run'])
        self.assertEqual(record['origin'],'script')
        self.assertEqual(record['rows'], [step(300), [1,300,0,12,3,1], [2,300,5,1,0,0,0,512,64,1,1,2]])
        self.assertNotIn('Private path', json.dumps(record))
        self.assertFalse(record['complete'])

    def test_rejects_gaps_foreign_runs_bad_numbers_and_row_order(self):
        first = packet(done=0)
        for bad in (dict(packet(),seq=True),packet(1),None,dict(first,run='d'*32),
                    packet(rows=[]),packet(rows=[step(0,wall=0)]),packet(rows=[step(5),step(4)]),
                    packet(rows=[step(0,wall=33)]), packet(rows=[step(0,mark=True)]),
                    packet(notes=[[12,1,0,'']]),packet(notes=[[0,0,0,'\t']]),
                    packet(notes=[[3,0,0,'hi\r']]),packet(notes=[[1,0,0,'🌾'*401]])):
            with self.assertRaises(ValueError):
                combine(HEADER, [bad], 'guest')
        for packets in ([first,packet(2)],[packet(),packet(1)],[first,first]):
            with self.assertRaises(ValueError):
                combine(HEADER, packets, 'guest')
        with self.assertRaises(ValueError):
            validate(dict(combine(HEADER,[first],'owner'),origin='../script'))

    def test_offline_map_marks_incomplete_and_quotes_untrusted_notes(self):
        note = '</script><b>observation</b>'
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)/'script'/HEADER['run']
            folder.mkdir(parents=True)
            (folder/'start.json').write_text(json.dumps(HEADER))
            (folder/'0000.json').write_text(json.dumps(packet(done=0)))
            self.assertFalse(read_native(folder)['complete'])
            (folder/'0001.json').write_text(json.dumps(packet(1,[],[[0,1,2,''],[0,0,0,note]])))
            record = read_native(folder)
            self.assertEqual(record['notes'], [[0,1,2,''],[0,0,0,note]])
            path, info = save(record, Path(d)/'reports')
            self.assertTrue(record['complete'])
            self.assertNotIn(note, path.read_text(encoding='utf-8'))
            self.assertEqual((path,info), save(read_native(folder),Path(d)/'reports'))
            self.assertEqual(json.loads(path.with_suffix('.json').read_text()),record)
            with self.assertRaises(FileExistsError):
                save(dict(record,notes=[]),Path(d)/'reports')
