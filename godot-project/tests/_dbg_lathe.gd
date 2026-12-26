extends SceneTree
func _init():
	var sp := SDFFieldResource.make_lathe_profile_preset("flask")
	var pts := sp.get_smoothed_points(6)
	print("FLASK_PTS count=", pts.size(), " first=", pts[0], " last=", pts[pts.size()-1])
	for i in range(pts.size()):
		if pts[i].x < 0.25 or pts[i].x > 0.45:
			print("  PT ", i, ": ", pts[i])
	var sp2 := Spline2DResource.new()
	sp2.set_wrap(false)
	sp2.set_default_curve_type(0)
	sp2.add_point(Vector2(0.0, -0.4))
	sp2.add_point(Vector2(0.35, -0.4))
	sp2.add_point(Vector2(0.35, 0.4))
	sp2.add_point(Vector2(0.0, 0.4))
	var pts2 := sp2.get_smoothed_points(6)
	print("SOLID_PTS count=", pts2.size(), " pts=", pts2)
	var f := SDFFieldResource.new()
	var l := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE, "Solid")
	l["source_resource"] = sp2
	l["lathe_closed"] = true
	l["radius"] = 0.0
	f.add_layer(l)
	print("SOLID base_ops=", f.get_base_op_count(), " payloads=", f.get_payload_count())
	print("SOLID (0,0,0)=", f.evaluate_sdf_3d(Vector3(0,0,0)), " (0.1,0,0)=", f.evaluate_sdf_3d(Vector3(0.1,0,0)), " (0.6,0,0)=", f.evaluate_sdf_3d(Vector3(0.6,0,0)), " (0.8,0,0)=", f.evaluate_sdf_3d(Vector3(0.8,0,0)))
	var f_raw := SDFFieldResource.new()
	f_raw.compile_from_spline_lathe(sp2, true, 0.0, 0.0, 0, 0, 0.0, 0, 6, SDFFieldResource.COMBINE_UNION, 0.0)
	print("RAW SOLID (0,0,0)=", f_raw.evaluate_sdf_3d(Vector3(0,0,0)), " (0.1,0,0)=", f_raw.evaluate_sdf_3d(Vector3(0.1,0,0)), " (0.6,0,0)=", f_raw.evaluate_sdf_3d(Vector3(0.6,0,0)))
	quit(0)
