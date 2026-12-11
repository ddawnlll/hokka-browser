import Damage

-- Core theorems
#print axioms HokkaDamage.damage_sound
#print axioms HokkaDamage.incremental_exact
#print axioms HokkaDamage.damage_monotone
#print axioms HokkaDamage.full_repaint_sound
#print axioms HokkaDamage.damage_union_sound
#print axioms HokkaDamage.pointwise_propagation
#print axioms HokkaDamage.cache_generation_sound

-- Integer & rounded RGBA8 theorems
#print axioms HokkaDamage.rect_union_contains
#print axioms HokkaDamage.rect_inter_iff
#print axioms HokkaDamage.rect_dilate_contains
#print axioms HokkaDamage.rgba8_over_not_associative
#print axioms HokkaDamage.evalPaintOrder_congr

-- Propagation & scroll theorems
#print axioms HokkaDamage.move_damage_sound
#print axioms HokkaDamage.insert_damage_sound
#print axioms HokkaDamage.delete_damage_sound
#print axioms HokkaDamage.zorder_swap_damage_sound
#print axioms HokkaDamage.clip_change_damage_sound
#print axioms HokkaDamage.local_filter_propagation
#print axioms HokkaDamage.backdrop_propagation_sound
#print axioms HokkaDamage.scroll_reuse_sound
#print axioms HokkaDamage.fixed_overlay_scroll_sound

-- Counterexamples for all 8 unsafe rules
#print axioms HokkaDamage.new_bounds_only_counterexample
#print axioms HokkaDamage.missing_deleted_object_counterexample
#print axioms HokkaDamage.incorrect_occlusion_counterexample
#print axioms HokkaDamage.blur_without_expansion_counterexample
#print axioms HokkaDamage.fractional_scroll_counterexample
#print axioms HokkaDamage.changed_backdrop_counterexample
#print axioms HokkaDamage.stale_cached_resource_counterexample
#print axioms HokkaDamage.invalid_swapchain_counterexample
