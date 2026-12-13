'use strict';
'require view';
'require form';
'require rpc';
'require poll';

var listServices = rpc.declare({
	object: 'service',
	method: 'list',
	params: [ 'name' ],
	expect: { '': {} }
});

function updateStatus(node) {
	return listServices('hlk-display').then(function(services) {
		var service = services['hlk-display'];
		var panel = service && service.instances && service.instances.panel;
		node.textContent = panel && panel.running ? _('Running') : _('Stopped');
	}).catch(function() {
		node.textContent = _('Status unavailable');
	});
}

return view.extend({
	render: function() {
		var m = new form.Map('hlk_display', _('HLK Display'));
		var s = m.section(form.NamedSection, 'main', 'display', _('ST7789V color bars'));
		var status = E('span', { 'role': 'status' }, _('Checking status…'));
		var o = s.option(form.DummyValue, '_status', _('Service status'));
		o.renderWidget = function() { return status; };

		o = s.option(form.Flag, 'enabled', _('Enable display'));
		o.default = '0';
		o.rmempty = false;

		o = s.option(form.Flag, 'use_cs', _('Drive CS on JP3-12'),
			_('Enable only when JP3-12 is wired to the panel CS input. Leave off if CS is grounded or absent.'));
		o.default = '0';
		o.rmempty = false;

		o = s.option(form.Flag, 'fullscreen', _('Full screen'),
			_('Display 320 × 240 color bars instead of a centered 160 × 64 pattern.'));
		o.default = '0';
		o.rmempty = false;

		return m.render().then(function(node) {
			poll.add(function() { return updateStatus(status); }, 5);
			return node;
		});
	}
});
