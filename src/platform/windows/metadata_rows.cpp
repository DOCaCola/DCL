#include "stored_grid_fields.hpp"
#include <chrono>
#include "paint_style_names.hpp"
#include <dcl/windows_metadata_rows.hpp>
#include <dcl/windows_colors.hpp>
#include "utf_conversion.hpp"
#include "font_editor_values.hpp"
#include "property_presentations.hpp"
#include "checked_item_rows.hpp"
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_edits.hpp>
#include <cmath>
#include <dcl/windows_tree.hpp>
#include "image_edit_profile.hpp"
#include "callback_failure.hpp"
#include "../../core/presentation_values.hpp"
#include <algorithm>
#include <charconv>
#include <climits>
#include <type_traits>
#include <utility>

namespace Dcl
{
	namespace
	{
		TMetadataValue ReadValue(const TMetadataPresentationSource& S, std::string_view Name)
		{
			return Detail::ApplicationCallback(
				[&]
				{
					return S.Read(Name);
				});
		}

		std::unique_ptr<TMetadataPresentationSource> FollowSource(const TMetadataPresentationSource& S, const TMetadataContextStep& Step)
		{
			return Detail::ApplicationCallback(
				[&]
				{
					return S.Follow(Step);
				});
		}

		std::optional<TFontValue> ParentFontBasis(const TMetadataPresentationSource& Source)
		{
			const auto* Current = &Source;
			std::unique_ptr<TMetadataPresentationSource> Parent;
			for (;;)
			{
				const auto* P = Current->GetType().FindProperty("Parent");
				if (!P || P->GetKind() != TValueKind::ComponentReference)
					return {};
				if (std::get<TMetadataReferenceValue>(ReadValue(*Current, "Parent")).Token.empty())
					return TFontValue{ TSystemMessageFont{} };
				auto Next = FollowSource(*Current, { TMetadataContextStepKind::Reference, "Parent" });
				if (!Next)
					return {};
				const auto* Font = Next->GetType().FindProperty("Font");
				if (!Font || Font->GetKind() != TValueKind::Font)
					return {};
				const auto Value = std::get<TFontValue>(ReadValue(*Next, "Font"));
				if (!std::holds_alternative<TParentFont>(Value))
					return Value;
				Parent = std::move(Next);
				Current = Parent.get();
			}
		}

		class TContentColorProvider final : public TMetadataPropertyProvider
		{
		public:
			bool SupportsParentColor() const noexcept override
			{
				return true;
			}

			const TSystemColor SemanticDefault;

			explicit TContentColorProvider(TSystemColor Value)
				: SemanticDefault(Value)
			{
			}

		private:
			TMetadataEditorContext DoPrepare(const TMetadataPresentationSource&, const TPropertyDescriptor&) const override;

			TMetadataPatchResult DoConvert(const TPropertyDescriptor& P, const TPropertyDialogValue& Input) const override
			{
				return Detail::FrameworkCallback(
					[&]() -> TMetadataPatchResult
					{
						if (const auto* V = std::get_if<TColorValue>(&Input))
						{
							Detail::ValidateColorValue(*V);
							return { { { std::string(P.GetName()), *V } }, {}, {} };
						}
						return { {}, L"The Color editor requires a typed color value.", {} };
					});
			}
		};

		TColorValue ParentColorBasis(const TMetadataPresentationSource& Source, std::string_view Name, TSystemColor Default)
		{
			const auto* Current = &Source;
			std::unique_ptr<TMetadataPresentationSource> Parent;
			for (;;)
			{
				const bool Node = Current->GetType().IsA(TTreeNode::StaticIdentity());
				const TMetadataContextStep Step = Node ? TMetadataContextStep{ TMetadataContextStepKind::Owner, {} }
													   : TMetadataContextStep{ TMetadataContextStepKind::Reference, "Parent" };
				if (!Node)
				{
					const auto* P = Current->GetType().FindProperty("Parent");
					if (!P || P->GetKind() != TValueKind::ComponentReference ||
						std::get<TMetadataReferenceValue>(ReadValue(*Current, "Parent")).Token.empty())
						return Default;
				}
				auto Next = FollowSource(*Current, Step);
				if (!Next)
					return Default;
				const auto* Color = Next->GetType().FindProperty(Name);
				const auto* Provider = Color ? Color->GetMetadataProvider() : nullptr;
				if (!Provider || Color->GetKind() != TValueKind::Color || !Provider->SupportsParentColor())
					return Default;
				const auto Value = std::get<TColorValue>(ReadValue(*Next, Name));
				if (!std::holds_alternative<TParentColor>(Value))
					return Value;
				Parent = std::move(Next);
				Current = Parent.get();
			}
		}

		TMetadataEditorContext ColorContext(
			const TMetadataPresentationSource& S, const TPropertyDescriptor& P, std::optional<TSystemColor> SemanticDefault)
		{
			TMetadataEditorContext C;
			if (P.GetKind() != TValueKind::Color)
			{
				C.ReadOnlyReason = L"The Color editor requires a typed color property.";
				return C;
			}
			C.Editor = TPropertyEditorKind::Dialog;
			C.DialogValue = std::get<TColorValue>(ReadValue(S, P.GetName()));
			C.ColorOptions.emplace();
			C.ColorOptions->SemanticDefault = SemanticDefault;
			if (SemanticDefault)
				C.ColorOptions->ParentColor = ParentColorBasis(S, P.GetName(), *SemanticDefault);
			C.Description = L"Choose Parent, a named system role, or RGB. High contrast uses the target's semantic default.";
			return C;
		}

		TMetadataEditorContext TContentColorProvider::DoPrepare(const TMetadataPresentationSource& S, const TPropertyDescriptor& P) const
		{
			return Detail::FrameworkCallback(
				[&]
				{
					return ColorContext(S, P, SemanticDefault);
				});
		}

		bool SameValue(const TMetadataValue& A, const TMetadataValue& B)
		{
			if (const auto* R = std::get_if<TMetadataReferenceValue>(&A))
			{
				const auto* S = std::get_if<TMetadataReferenceValue>(&B);
				return S && R->Token == S->Token;
			}
			return A == B;
		}

		bool SingleLine(std::wstring_view Text)
		{
			(void)Detail::Utf8(Text);
			return std::none_of(Text.begin(), Text.end(),
				[](wchar_t C)
				{
					return C == 0 || C == L'\r' || C == L'\n';
				});
		}

		const TMetadataPropertySnapshot* Property(const TMetadataObjectSnapshot& Object, std::string_view Name)
		{
			for (const auto& P : Object.Properties)
				if (P.Property->GetName() == Name)
					return &P;
			return nullptr;
		}

		void ReadOnly(TPropertyGridRow& Row, std::wstring_view Reason)
		{
			if (Reason.empty())
				return;
			Row.ReadOnly = true;
			if (!Row.Description.empty())
				Row.Description += L"\n";
			Row.Description += Reason;
		}

		bool HasPreparedWrite(const TMetadataObjectSnapshot& Object, const TPropertyDescriptor& P)
		{
			for (const auto* G : Object.Type->GetEffectiveGroups())
				if (std::find(G->GetMembers().begin(), G->GetMembers().end(), P.GetName()) != G->GetMembers().end())
					return G->HasPreparedWrite();
			return P.HasPreparedWrite();
		}

		bool Compatible(const TPropertyDescriptor& A, const TPropertyDescriptor& B)
		{
			return A.GetKind() == B.GetKind() && A.GetRole() == B.GetRole() && A.GetReferenceType() == B.GetReferenceType();
		}

		struct TGeometryFieldInfo
		{
			std::string_view Key;
			std::wstring_view Label;
			bool Pixels = false;
		};

		constexpr std::array ChildGeometryFields{ TGeometryFieldInfo{ "x", L"X" }, TGeometryFieldInfo{ "y", L"Y" },
			TGeometryFieldInfo{ "width", L"Width" }, TGeometryFieldInfo{ "height", L"Height" } };
		constexpr std::array FormGeometryFields{ TGeometryFieldInfo{ "x", L"Desktop X", true }, TGeometryFieldInfo{ "y", L"Desktop Y", true },
			TGeometryFieldInfo{ "clientWidth", L"Client width" }, TGeometryFieldInfo{ "clientHeight", L"Client height" } };

		std::optional<int> GeometryFieldValue(const TControlGeometry& Geometry, std::string_view Key)
		{
			if (const auto* Child = std::get_if<TChildGeometry>(&Geometry))
			{
				if (Key == "x")
					return Child->Position.X;
				if (Key == "y")
					return Child->Position.Y;
				if (Key == "width")
					return Child->Width;
				if (Key == "height")
					return Child->Height;
			}
			else if (const auto* Form = std::get_if<TFormGeometry>(&Geometry))
			{
				if (Key == "x")
					return Form->DesktopPosition.X;
				if (Key == "y")
					return Form->DesktopPosition.Y;
				if (Key == "clientWidth")
					return Form->ClientSize.Width;
				if (Key == "clientHeight")
					return Form->ClientSize.Height;
			}
			return {};
		}

		TControlGeometry WithGeometryField(TControlGeometry Geometry, std::string_view Key, int Value)
		{
			if (auto* Child = std::get_if<TChildGeometry>(&Geometry))
			{
				if (Key == "x")
					Child->Position.X = Value;
				else if (Key == "y")
					Child->Position.Y = Value;
				else if (Key == "width" && Child->Width)
					Child->Width = Value;
				else if (Key == "height" && Child->Height)
					Child->Height = Value;
				else
					throw std::invalid_argument("This child geometry field is not authored.");
			}
			else if (auto* Form = std::get_if<TFormGeometry>(&Geometry))
			{
				if (Key == "x")
					Form->DesktopPosition.X = Value;
				else if (Key == "y")
					Form->DesktopPosition.Y = Value;
				else if (Key == "clientWidth")
					Form->ClientSize.Width = Value;
				else if (Key == "clientHeight")
					Form->ClientSize.Height = Value;
				else
					throw std::invalid_argument("This form geometry field is not authored.");
			}
			else
				throw std::invalid_argument("This geometry is managed.");
			TControl::ValidateGeometry(Geometry);
			return Geometry;
		}

		TListDataEditValue ListValue(const TMetadataPresentationSource& S)
		{
			TListDataEditValue V;
			V.Style = static_cast<TListViewStyle>(std::get<std::int64_t>(ReadValue(S, "Style")));
			V.ShowColumnHeaders = std::get<bool>(ReadValue(S, "ShowColumnHeaders"));
			V.Columns = std::get<TListColumnCollection>(ReadValue(S, "Columns"));
			V.Items = std::get<TListItemCollection>(ReadValue(S, "Items"));
			V.Groups = std::get<TListGroupCollection>(ReadValue(S, "Groups"));
			V.SelectedKey = std::get<std::string>(ReadValue(S, "SelectedKey"));
			V.FocusedKey = std::get<std::string>(ReadValue(S, "FocusedKey"));
			const auto W = std::get<std::int64_t>(ReadValue(S, "IconSpacingWidth")), H = std::get<std::int64_t>(ReadValue(S, "IconSpacingHeight"));
			if (W < 0 && H < 0)
				V.IconSpacing = {};
			else if (W >= 4 && W <= 65535 && H >= 4 && H <= 65535)
				V.IconSpacing = TLogicalSize{ static_cast<int>(W), static_cast<int>(H) };
			else
				throw std::out_of_range("List spacing requires automatic or a complete explicit pair.");
			return V;
		}

		struct TDepthPresentation
		{
			TImageColorDepth Depth;
			std::wstring_view Label;
		};

		TDepthPresentation ImageDepth(std::int64_t V)
		{
			switch (V)
			{
				case 16:
					return { TImageColorDepth::Color16, L"RGB16" };
				case 24:
					return { TImageColorDepth::Color24, L"RGB24" };
				case 32:
					return { TImageColorDepth::Color32, L"RGBA32" };
			}
			throw std::out_of_range("Image depth requires RGB16, RGB24 or RGBA32.");
		}

		class TIntegerRangeProvider final : public TMetadataPropertyProvider
		{
			std::string Min, Max, Step;

			static std::optional<int> Integer(const TMetadataValue& Value, TPropertyWireFormat Format)
			{
				if (const auto* Number = std::get_if<std::int64_t>(&Value))
				{
					if (std::in_range<int>(*Number))
						return static_cast<int>(*Number);
					return {};
				}
				const auto& Text = std::get<std::wstring>(Value);
				if (Format == TPropertyWireFormat::Decimal)
				{
					const auto Decimal = TDecimal::Parse(Text);
					auto N = Decimal.GetCoefficient();
					for (auto Scale = Decimal.GetScale(); Scale; --Scale)
					{
						if (N % 10)
							return {};
						N /= 10;
					}
					if (std::in_range<int>(N))
						return static_cast<int>(N);
					return {};
				}
				const auto Bytes = Detail::Utf8(Text);
				double N;
				const auto End = std::from_chars(Bytes.data(), Bytes.data() + Bytes.size(), N);
				if (End.ec != std::errc{} || End.ptr != Bytes.data() + Bytes.size() || N < INT_MIN || N > INT_MAX || N != std::trunc(N))
					return {};
				return static_cast<int>(N);
			}

			TMetadataEditorContext DoPrepare(const TMetadataPresentationSource& Source, const TPropertyDescriptor& Property) const override
			{
				return Detail::FrameworkCallback(
					[&]
					{
						const auto Read = [&](std::string_view Name)
						{
							return Integer(ReadValue(Source, Name), Property.GetWireFormat());
						};
						TMetadataEditorContext Context;
						const auto Low = Read(Min), High = Read(Max), Value = Read(Property.GetName());
						const auto Increment = Step.empty() ? std::optional<int>(1) : Read(Step);
						if (Low && High && Value && Increment && *Low < *High && *Value >= *Low && *Value <= *High && *Increment > 0)
						{
							Context.IntegerRange = TMetadataIntegerRange{ *Low, *High, *Increment };
							Context.DisplayValue = std::to_wstring(*Value);
						}
						return Context;
					});
			}

			TMetadataPatchResult DoConvert(const TPropertyDescriptor&, const TPropertyDialogValue&) const override
			{
				return { {}, L"Range values use the scalar editor.", {} };
			}

		public:
			TIntegerRangeProvider(std::string_view Low, std::string_view High, std::string_view Increment)
				: Min(Low)
				, Max(High)
				, Step(Increment)
			{
			}
		};

#include "checked_items_presentation.inc"

		class TStockProvider final : public TMetadataPropertyProvider
		{
		public:
			TStockPropertyPresentation Kind;

			explicit TStockProvider(TStockPropertyPresentation V)
				: Kind(V)
			{
				if (V < TStockPropertyPresentation::ImageCollection || V > TStockPropertyPresentation::NamedSet)
					throw std::invalid_argument("Unknown stock property presentation.");
			}

			TMetadataEditorContext DoPrepare(const TMetadataPresentationSource& S, const TPropertyDescriptor& P) const override
			{
				return Detail::FrameworkCallback(
					[&]() -> TMetadataEditorContext
					{
						TMetadataEditorContext C;
						const auto Require = [&](std::initializer_list<std::pair<std::string_view, TValueKind>> Fields)
						{
							const auto& Type = S.GetType();
							for (const auto& [Name, Kind] : Fields)
							{
								const auto* Field = Type.FindProperty(Name);
								if (!Field || Field->GetKind() != Kind)
									return L"The declared editor context requires " + Detail::Wide(Name) + L" with its declared value kind.";
							}
							return std::wstring{};
						};
						switch (Kind)
						{
							case TStockPropertyPresentation::Pen:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Pen } });
								break;
							case TStockPropertyPresentation::Brush:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Brush } });
								break;
							case TStockPropertyPresentation::Picture:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::ImageCollection } });
								break;
							case TStockPropertyPresentation::TrendSeries:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::TrendSeries } });
								break;
							case TStockPropertyPresentation::TrendScale:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::TrendScale } });
								break;
							case TStockPropertyPresentation::TrendReferenceLine:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::TrendReferenceLine } });
								break;
							case TStockPropertyPresentation::GestureDefinitions:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::GestureDefinitions } });
								break;
							case TStockPropertyPresentation::DataGridColumns:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::DataGridColumns } });
								break;
							case TStockPropertyPresentation::HeaderSections:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::HeaderSections } });
								break;
							case TStockPropertyPresentation::ValueItemProps:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::ValueItemProps } });
								break;
							case TStockPropertyPresentation::GridTracks:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::GridTracks } });
								break;
							case TStockPropertyPresentation::DataGridRows:
								C.ReadOnlyReason =
									Require({ { P.GetName(), TValueKind::Utf16StringList }, { "Columns", TValueKind::DataGridColumns } });
								break;
							case TStockPropertyPresentation::GridCells:
								C.ReadOnlyReason = Require({ { "Cells", TValueKind::Utf16StringList }, { "ColCount", TValueKind::Integer },
									{ "RowCount", TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::ComboExItems:
								C.ReadOnlyReason = Require({ { "Items", TValueKind::ComboExItems }, { "ItemIndex", TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::Civil:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Civil } });
								break;
							case TStockPropertyPresentation::Insets:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Insets } });
								break;
							case TStockPropertyPresentation::ScrollBar:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::ScrollBar } });
								break;
							case TStockPropertyPresentation::AccessibleText:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::AccessibleText } });
								break;
							case TStockPropertyPresentation::Color:
								return ColorContext(S, P, {});
							case TStockPropertyPresentation::Font:
								C.ReadOnlyReason = S.GetType().GetVisualCapabilities().Visual
									? Require({ { P.GetName(), TValueKind::Font }, { "Parent", TValueKind::ComponentReference } })
									: Require({ { P.GetName(), TValueKind::Font } });
								break;
							case TStockPropertyPresentation::Geometry:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Geometry } });
								break;
							case TStockPropertyPresentation::StringList:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Utf16StringList } });
								break;
							case TStockPropertyPresentation::StatusBarPanels:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::StatusBarPanelCollection } });
								break;
							case TStockPropertyPresentation::ImageCollection:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::ImageCollection }, { "SourceWidth", TValueKind::Integer },
									{ "SourceHeight", TValueKind::Integer }, { "DisplayWidth", TValueKind::Integer },
									{ "DisplayHeight", TValueKind::Integer }, { "ColorDepth", TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::ImageProfile:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Integer }, { "Images", TValueKind::ImageCollection } });
								break;
							case TStockPropertyPresentation::NamedSet:
								if (P.GetSetMembers().empty())
									C.ReadOnlyReason = L"The set editor requires named members.";
								else
									C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::ImageIndex:
							case TStockPropertyPresentation::ListSpacingHeight:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::FileFilters:
								C.ReadOnlyReason =
									Require({ { P.GetName(), TValueKind::FileDialogFilterCollection }, { "FilterIndex", TValueKind::Integer } });
								break;
							case TStockPropertyPresentation::ListSelectedKey:
							case TStockPropertyPresentation::ListFocusedKey:
								C.ReadOnlyReason = Require({ { P.GetName(), TValueKind::String }, { "Items", TValueKind::ListItemCollection } });
								break;
							case TStockPropertyPresentation::ListColumns:
							case TStockPropertyPresentation::ListItems:
							case TStockPropertyPresentation::ListGroups:
							case TStockPropertyPresentation::ListSpacing:
								if (P.GetName() !=
									(Kind == TStockPropertyPresentation::ListColumns         ? "Columns"
											: Kind == TStockPropertyPresentation::ListItems  ? "Items"
											: Kind == TStockPropertyPresentation::ListGroups ? "Groups"
																							 : "IconSpacingWidth"))
								{
									C.ReadOnlyReason = L"This stock List editor requires its declared property name.";
									break;
								}
								C.ReadOnlyReason = Require({ { "Style", TValueKind::Integer }, { "ShowColumnHeaders", TValueKind::Boolean },
									{ "Columns", TValueKind::ListColumnCollection }, { "Items", TValueKind::ListItemCollection },
									{ "Groups", TValueKind::ListGroupCollection }, { "SelectedKey", TValueKind::String },
									{ "FocusedKey", TValueKind::String }, { "IconSpacingWidth", TValueKind::Integer },
									{ "IconSpacingHeight", TValueKind::Integer }, { "SmallImages", TValueKind::ComponentReference },
									{ "LargeImages", TValueKind::ComponentReference } });
								break;
						}
						if (!C.ReadOnlyReason.empty())
							return C;
						switch (Kind)
						{
							case TStockPropertyPresentation::NamedSet:
							{
								const auto Bits = std::get<std::int64_t>(ReadValue(S, P.GetName()));
								std::wstring Summary;
								for (const auto& Member : P.GetSetMembers())
								{
									const auto Label = Detail::Wide(Member.Name);
									const bool Enabled = (Bits & Member.Bit) != 0;
									C.Members.push_back({ Member.Name, Label, L"Enable " + Label + L".", Enabled });
									if (Enabled)
									{
										if (!Summary.empty())
											Summary += L", ";
										Summary += Label;
									}
								}
								C.DisplayValue = Summary.empty() ? L"None" : std::move(Summary);
								break;
							}
							case TStockPropertyPresentation::TrendSeries:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TTrendSeries>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::TrendScale:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TTrendScale>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::TrendReferenceLine:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TOptionalTrendReferenceLine>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::GestureDefinitions:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TGestureDefinitions>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::DataGridColumns:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TDataGridColumns>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::HeaderSections:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<THeaderSections>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::ValueItemProps:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TValueItemProps>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::GridTracks:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::get<TGridTracks>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::DataGridRows:
							{
								const auto Columns = std::get<TDataGridColumns>(ReadValue(S, "Columns"));
								if (!Columns.GetCount())
								{
									C.ReadOnlyReason = L"Define columns before adding rows.";
									break;
								}
								std::vector<std::wstring> Labels;
								for (auto [Field, Definition] : Detail::StoredGridFields(Columns))
								{
									const auto Caption =
										Definition.Column < 0 ? L"Image " + std::to_wstring(Field) : Columns.Get(Definition.Column).Caption;
									Labels.push_back((Caption.empty() ? L"Field " + std::to_wstring(Field) : Caption) + L" (" +
										std::wstring(DataGridKindNames.at(static_cast<unsigned>(Definition.Kind))) + L")");
								}
								const auto Cells = std::get<TStringList>(ReadValue(S, P.GetName()));
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = TGridCellsEditValue{ Detail::CheckedIntegerCast<int>(Labels.size()),
									Detail::CheckedIntegerCast<int>(Cells.GetCount() / Labels.size()), Cells,
									TStringList(std::vector<std::wstring_view>(Labels.begin(), Labels.end())) };
								break;
							}
							case TStockPropertyPresentation::GridCells:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue =
									TGridCellsEditValue{ Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(ReadValue(S, "ColCount"))),
										Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(ReadValue(S, "RowCount"))),
										std::get<TStringList>(ReadValue(S, "Cells")) };
								break;
							case TStockPropertyPresentation::ComboExItems:
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = TComboExEditValue{ std::get<TComboExItems>(ReadValue(S, "Items")),
									static_cast<int>(std::get<std::int64_t>(ReadValue(S, "ItemIndex"))) };
								break;
							case TStockPropertyPresentation::Civil:
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = std::get<TCivilPropertyValue>(ReadValue(S, P.GetName()));
								C.CivilLimits.emplace();
								if (P.GetName() == "Time")
								{
									C.CivilLimits->Role = TCivilEditorRole::Time;
									break;
								}
								if (P.GetName() == "Date" && S.GetType().FindProperty("MinYear"))
								{
									C.CivilLimits->Role = TCivilEditorRole::Date;
									const auto Min = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(ReadValue(S, "MinYear")));
									const auto Max = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(ReadValue(S, "MaxYear")));
									C.CivilLimits->Min = TCivilDate(Min, 1, 1);
									C.CivilLimits->Max = TCivilDate(Max, 12, 31);
									break;
								}
								C.CivilLimits->Role = P.GetName() == "DateTime" ? TCivilEditorRole::DateTime : TCivilEditorRole::Bound;
								if (P.GetName() != "MinDate")
									C.CivilLimits->Min = std::get<TCivilDate>(std::get<TCivilPropertyValue>(ReadValue(S, "MinDate")));
								if (P.GetName() != "MaxDate")
									C.CivilLimits->Max = std::get<TCivilDate>(std::get<TCivilPropertyValue>(ReadValue(S, "MaxDate")));
								if (P.GetName() == "Date" || P.GetName() == "EndDate")
								{
									const auto Start = std::get<TCivilPropertyValue>(ReadValue(S, "Date"));
									const auto End = std::get<TCivilPropertyValue>(ReadValue(S, "EndDate"));
									const auto Length = std::chrono::days{ std::get<std::int64_t>(ReadValue(S, "MaxSelectRange")) - 1 };
									const auto Days = [](TCivilDate D)
									{
										return std::chrono::sys_days{ std::chrono::year{ D.GetYear() } / D.GetMonth() / D.GetDay() };
									};
									const auto Civil = [](std::chrono::sys_days D)
									{
										const std::chrono::year_month_day Y{ D };
										return TCivilDate{ int(Y.year()), int(unsigned(Y.month())), int(unsigned(Y.day())) };
									};
									auto& Limits = *C.CivilLimits;
									if (P.GetName() == "Date")
									{
										Limits.Role = TCivilEditorRole::Date;
										if (const auto* Last = std::get_if<TCivilDate>(&End))
										{
											Limits.Role = TCivilEditorRole::Bound;
											Limits.Max = *Last;
											Limits.Min = Civil(std::max(Days(Limits.Min), Days(*Last) - Length));
										}
									}
									else
									{
										Limits.Role = TCivilEditorRole::SameAsStart;
										if (const auto* First = std::get_if<TCivilDate>(&Start); First && std::get<bool>(ReadValue(S, "MultiSelect")))
										{
											Limits.Role = TCivilEditorRole::EndDate;
											Limits.Min = *First;
											Limits.Max = Civil(std::min(Days(Limits.Max), Days(*First) + Length));
										}
									}
								}
								break;
							case TStockPropertyPresentation::Pen:
							case TStockPropertyPresentation::Brush:
								C.Editor = TPropertyEditorKind::Dialog;
								if (Kind == TStockPropertyPresentation::Pen)
									C.DialogValue = std::get<TPenValue>(ReadValue(S, P.GetName()));
								else
									C.DialogValue = std::get<TBrushValue>(ReadValue(S, P.GetName()));
								C.ColorOptions.emplace();
								C.ColorOptions->ParentColor =
									ParentColorBasis(S, Kind == TStockPropertyPresentation::Pen ? "TextColor" : "BackgroundColor",
										Kind == TStockPropertyPresentation::Pen ? TSystemColor::ControlText : TSystemColor::ControlFace);
								{
									const auto EnumMember = [](std::string Key, std::wstring Label, auto Value, const auto& Names)
									{
										TMetadataRecordMember Member{ std::move(Key), std::move(Label), {}, static_cast<std::int64_t>(Value) };
										for (std::size_t I = 0; I < Names.size(); ++I)
											Member.Choices.emplace_back(Names[I], std::to_wstring(I));
										return Member;
									};
									if (Kind == TStockPropertyPresentation::Pen)
									{
										const auto& Pen = std::get<TPenValue>(*C.DialogValue);
										C.Members = { { "color", L"Color", L"Stroke color.", Pen.Color },
											{ "width", L"Width", L"Logical stroke width.", std::int64_t{ Pen.Width } },
											EnumMember("style", L"Style", Pen.Style, Detail::PenStyleNames),
											EnumMember("mode", L"Mode", Pen.Mode, Detail::PenModeNames) };
									}
									else
									{
										const auto& Brush = std::get<TBrushValue>(*C.DialogValue);
										C.Members = { { "color", L"Color", L"Fill color.", Brush.Color },
											EnumMember("style", L"Style", Brush.Style, Detail::BrushStyleNames) };
									}
								}
								C.Description = L"Edit the complete drawing style in a separate modal window; OK publishes one candidate.";
								break;
							case TStockPropertyPresentation::Picture:
							{
								TImageListDialogOptions O;
								O.Title = L"Picture Editor";
								O.CanonicalPicture = true;
								O.ProfileEditable = true;
								O.Images = std::get<TImageCollection>(ReadValue(S, P.GetName()));
								if (O.Images.GetCount() > 1)
									throw std::invalid_argument("Picture permits zero or one image asset.");
								if (O.Images.GetCount())
								{
									const auto& Entry = O.Images.GetAsset(0).GetVariant(0);
									O.SourceSize = { Entry.GetWidth(), Entry.GetHeight() };
									O.DisplaySize = { Entry.GetWidth(), Entry.GetHeight() };
								}
								O.Depth = TImageColorDepth::Color32;
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = TImageListEditValue(O.SourceSize, O.DisplaySize, O.Depth, O.Images);
								C.ImageOptions = O;
								C.Description = L"Replace or clear one image asset; source variants are preserved.";
								break;
							}
							case TStockPropertyPresentation::AccessibleText:
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = std::get<TAccessibleText>(ReadValue(S, P.GetName()));
								C.Description = L"Choose Auto or Explicit. Explicit empty text overrides the automatic text.";
								break;
							case TStockPropertyPresentation::Color:
								break;
							case TStockPropertyPresentation::Insets:
							{
								const auto Insets = std::get<TInsets>(ReadValue(S, P.GetName()));
								C.Members = { { "left", L"Left", L"Space on the left side.", std::int64_t{ Insets.Left } },
									{ "top", L"Top", L"Space on the top side.", std::int64_t{ Insets.Top } },
									{ "right", L"Right", L"Space on the right side.", std::int64_t{ Insets.Right } },
									{ "bottom", L"Bottom", L"Space on the bottom side.", std::int64_t{ Insets.Bottom } } };
								break;
							}
							case TStockPropertyPresentation::ScrollBar:
							{
								const auto V = std::get<TControlScrollBarValue>(ReadValue(S, P.GetName()));
								C.Members = { { "increment", L"Increment", L"Scroll step for the arrows and the mouse wheel.",
												  std::int64_t{ V.Increment } },
									{ "margin", L"Margin", L"Space kept around a control scrolled into view.", std::int64_t{ V.Margin } },
									{ "range", L"Range", L"Scrollable content size while AutoScroll is off. Setting it turns AutoScroll off.",
										std::int64_t{ V.Range } },
									{ "tracking", L"Tracking", L"Scroll while the thumb is dragged.", V.Tracking },
									{ "visible", L"Visible", L"Show this scroll bar.", V.Visible } };
								break;
							}
							case TStockPropertyPresentation::Font:
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = std::get<TFontValue>(ReadValue(S, P.GetName()));
								C.FontOptions.emplace();
								if (S.GetType().GetVisualCapabilities().Visual)
									C.FontOptions->InheritedFont = ParentFontBasis(S);
								C.FontOptions->Styles = Detail::FontStyleSummary(std::get<TFontValue>(*C.DialogValue));
								C.Description = L"Choose the parent font, the system message font or an explicit font.";
								break;
							case TStockPropertyPresentation::Geometry:
								C.Editor = TPropertyEditorKind::Parent;
								break;
							case TStockPropertyPresentation::StringList:
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = std::get<TStringList>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::StatusBarPanels:
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = std::get<TStatusBarPanelCollection>(ReadValue(S, P.GetName()));
								break;
							case TStockPropertyPresentation::ImageCollection:
							{
								TImageListDialogOptions O;
								const auto W = std::get<std::int64_t>(ReadValue(S, "SourceWidth")),
										   H = std::get<std::int64_t>(ReadValue(S, "SourceHeight"));
								if (W < 1 || W > INT_MAX || H < 1 || H > INT_MAX)
									throw std::out_of_range("Image dimensions must be positive integers.");
								O.SourceSize = { static_cast<int>(W), static_cast<int>(H) };
								const auto DW = std::get<std::int64_t>(ReadValue(S, "DisplayWidth")),
										   DH = std::get<std::int64_t>(ReadValue(S, "DisplayHeight"));
								if (DW < 1 || DW > INT_MAX || DH < 1 || DH > INT_MAX || W * DH != H * DW)
									throw std::out_of_range("Image display dimensions must be positive integers with the source aspect ratio.");
								O.DisplaySize = { static_cast<int>(DW), static_cast<int>(DH) };
								const auto Depth = ImageDepth(std::get<std::int64_t>(ReadValue(S, "ColorDepth")));
								O.Depth = Depth.Depth;
								O.Images = std::get<TImageCollection>(ReadValue(S, P.GetName()));
								O.ProfileEditable = true;
								TImageListEditValue V(O.SourceSize, O.DisplaySize, O.Depth, O.Images);
								for (std::size_t I = 0; I < V.Images.GetCount(); ++I)
									V.OriginalToFinal.emplace_back(I);
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = std::move(V);
								C.ImageOptions = O;
								C.RemapImageSource = true;
								C.DisplayValue = std::to_wstring(O.Images.GetCount()) + L" images, " + std::to_wstring(W) + L"×" +
									std::to_wstring(H) + L" source px, " + std::to_wstring(DW) + L"×" + std::to_wstring(DH) + L" display units, " +
									std::wstring(Depth.Label);
								break;
							}
							case TStockPropertyPresentation::ImageProfile:
								if (P.GetName() == "SourceWidth")
									C.DisplayName = L"Source Width";
								else if (P.GetName() == "SourceHeight")
									C.DisplayName = L"Source Height";
								else if (P.GetName() == "DisplayWidth")
									C.DisplayName = L"Display Width";
								else if (P.GetName() == "DisplayHeight")
									C.DisplayName = L"Display Height";
								else if (P.GetName() == "ColorDepth")
									C.DisplayName = L"Color Depth";
								break;
							case TStockPropertyPresentation::ImageIndex:
							{
								auto Owner = FollowSource(S, { TMetadataContextStepKind::Owner, {} });
								if (!Owner)
									break;
								const auto* ImagesProperty = Owner->GetType().FindProperty("Images");
								if (!ImagesProperty || ImagesProperty->GetKind() != TValueKind::ComponentReference)
								{
									C.ReadOnlyReason = L"The declared image choice context requires the owner's Images reference.";
									break;
								}
								const auto Ref = std::get<TMetadataReferenceValue>(ReadValue(*Owner, "Images"));
								if (Ref.Token.empty())
									break;
								auto Source = FollowSource(*Owner, { TMetadataContextStepKind::Reference, "Images" });
								if (!Source)
								{
									C.ReadOnlyReason = L"The configured image source is unavailable.";
									break;
								}
								const auto* Images = Source->GetType().FindProperty("Images");
								const auto* Provider = Images ? Images->GetMetadataProvider() : nullptr;
								if (!Provider)
								{
									C.ReadOnlyReason = L"The image source has no declared editor context.";
									break;
								}
								auto Context = Provider->Prepare(*Source, *Images);
								if (!Context.ImageOptions)
								{
									C.ReadOnlyReason = L"The image source did not provide an image profile.";
									break;
								}
								C.ImageOptions = std::move(Context.ImageOptions);
								C.ImageOptions->Mode = TImageListDialogMode::Choose;
								C.ImageSourceToken = Ref.Token;
								const auto Index = std::get<std::int64_t>(ReadValue(S, P.GetName()));
								C.ImageOptions->SelectedIndex = Index;
								C.Editor = TPropertyEditorKind::Dialog;
								C.DialogValue = Index;
								C.SingleSelection = true;
								if (Index == -1)
									C.DisplayValue = L"-1 (none)";
								break;
							}
							case TStockPropertyPresentation::FileFilters:
							{
								const auto Index = std::get<std::int64_t>(ReadValue(S, "FilterIndex"));
								if (Index < 0 || static_cast<std::uint64_t>(Index) > SIZE_MAX)
									throw std::out_of_range("Invalid configured filter index.");
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = TFileDialogFilterEditValue{ std::get<TFileDialogFilterCollection>(ReadValue(S, P.GetName())),
									static_cast<std::size_t>(Index) };
								C.Description = L"Edit the ordered filters and configured index in a separate modal window.";
								break;
							}
							case TStockPropertyPresentation::ListSpacingHeight:
								C.Hidden = true;
								break;
							case TStockPropertyPresentation::ListSelectedKey:
							case TStockPropertyPresentation::ListFocusedKey:
							{
								C.Editor = TPropertyEditorKind::Choice;
								C.Choices.emplace();
								C.Choices->emplace_back(L"(none)", L"");
								const auto Items = std::get<TListItemCollection>(ReadValue(S, "Items"));
								for (const auto& Item : Items.GetValues())
									if (Item.Enabled)
										C.Choices->emplace_back(Detail::Wide(Item.Key), Detail::Wide(Item.Key));
								if (std::get<std::string>(ReadValue(S, P.GetName())).empty())
									C.DisplayValue = L"(none)";
								break;
							}
							case TStockPropertyPresentation::ListColumns:
							case TStockPropertyPresentation::ListItems:
							case TStockPropertyPresentation::ListGroups:
							case TStockPropertyPresentation::ListSpacing:
							{
								const auto V = ListValue(S);
								C.Editor = TPropertyEditorKind::Dialog;
								C.SingleSelection = true;
								C.DialogValue = V;
								C.ListKind = Kind == TStockPropertyPresentation::ListColumns ? TListDataEditorKind::Columns
									: Kind == TStockPropertyPresentation::ListItems          ? TListDataEditorKind::Items
									: Kind == TStockPropertyPresentation::ListGroups         ? TListDataEditorKind::Groups
																							 : TListDataEditorKind::Spacing;
								unsigned Slot = 0;
								for (const auto Key : { "SmallImages", "LargeImages" })
								{
									const auto Ref = std::get<TMetadataReferenceValue>(ReadValue(S, Key));
									C.ListImageSourceTokens[Slot++] = Ref.Token;
									if (!Ref.Token.empty() && !FollowSource(S, { TMetadataContextStepKind::Reference, Key }))
										C.ReadOnlyReason =
											L"Collection editors require available image sources; clear or replace the unresolved image assignment first.";
								}
								if (Kind == TStockPropertyPresentation::ListSpacing)
								{
									C.Name = "IconSpacing";
									C.DisplayValue = V.IconSpacing
										? std::to_wstring(V.IconSpacing->Width) + L" × " + std::to_wstring(V.IconSpacing->Height)
										: L"Automatic";
									C.Description =
										L"Logical 96-unit spacing pair. Stored while Report is active; Automatic uses native defaults when Icon is realized.";
								}
								else
									C.Description = L"Opens a separate modal editor with one validated draft and one acceptance on OK.";
								break;
							}
						}
						return C;
					});
			}

			TMetadataPatchResult DoConvert(const TPropertyDescriptor& P, const TPropertyDialogValue& Input) const override
			{
				return Detail::FrameworkCallback(
					[&]() -> TMetadataPatchResult
					{
						TMetadataPatchResult R;
						const auto Add = [&](std::string_view Name, TPropertyValue V)
						{
							R.Values.push_back({ std::string(Name), std::move(V) });
						};
						switch (Kind)
						{
							case TStockPropertyPresentation::TrendSeries:
								if (const auto* V = std::get_if<TTrendSeries>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::TrendScale:
								if (const auto* V = std::get_if<TTrendScale>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::TrendReferenceLine:
								if (const auto* V = std::get_if<TOptionalTrendReferenceLine>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::GestureDefinitions:
								if (const auto* V = std::get_if<TGestureDefinitions>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::DataGridColumns:
								if (const auto* V = std::get_if<TDataGridColumns>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::HeaderSections:
								if (const auto* V = std::get_if<THeaderSections>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::ValueItemProps:
								if (const auto* V = std::get_if<TValueItemProps>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::GridTracks:
								if (const auto* V = std::get_if<TGridTracks>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::DataGridRows:
							case TStockPropertyPresentation::GridCells:
								if (const auto* V = std::get_if<TGridCellsEditValue>(&Input))
									Add(P.GetName(), V->Cells);
								break;
							case TStockPropertyPresentation::ComboExItems:
								if (const auto* V = std::get_if<TComboExEditValue>(&Input))
								{
									Add("Items", V->Items);
									Add("ItemIndex", std::int64_t{ V->ItemIndex });
								}
								break;
							case TStockPropertyPresentation::Civil:
								if (const auto* V = std::get_if<TCivilPropertyValue>(&Input))
								{
									P.Validate(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::Pen:
								if (const auto* V = std::get_if<TPenValue>(&Input))
								{
									Detail::ValidatePenValue(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::Brush:
								if (const auto* V = std::get_if<TBrushValue>(&Input))
								{
									Detail::ValidateBrushValue(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::Picture:
								if (const auto* V = std::get_if<TImageListEditValue>(&Input))
								{
									if (V->Images.GetCount() > 1)
										return { {}, L"Picture permits zero or one image asset." };
									Add(P.GetName(), V->Images);
								}
								break;
							case TStockPropertyPresentation::AccessibleText:
								if (const auto* V = std::get_if<TAccessibleText>(&Input))
								{
									Detail::ValidateAccessibleText(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::Color:
								if (const auto* V = std::get_if<TColorValue>(&Input))
								{
									Detail::ValidateColorValue(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::Font:
								if (const auto* V = std::get_if<TFontValue>(&Input))
								{
									Detail::ValidateFontValue(*V);
									Add(P.GetName(), *V);
								}
								break;
							case TStockPropertyPresentation::StringList:
								if (const auto* V = std::get_if<TStringList>(&Input))
									Add(P.GetName(), *V);
								break;
							case TStockPropertyPresentation::StatusBarPanels:
								if (const auto* V = std::get_if<TStatusBarPanelCollection>(&Input))
									Add(P.GetName(), *V);
								break;
							case TStockPropertyPresentation::ImageCollection:
								if (const auto* V = std::get_if<TImageListEditValue>(&Input))
									return { {}, {}, *V };
								break;
							case TStockPropertyPresentation::ImageIndex:
								if (const auto* V = std::get_if<std::int64_t>(&Input))
									Add(P.GetName(), *V);
								break;
							case TStockPropertyPresentation::FileFilters:
								if (const auto* V = std::get_if<TFileDialogFilterEditValue>(&Input))
								{
									if (V->FilterIndex > INT64_MAX)
										return { {}, L"The configured filter index exceeds the metadata range." };
									Add(P.GetName(), V->Filters);
									Add("FilterIndex", static_cast<std::int64_t>(V->FilterIndex));
								}
								break;
							case TStockPropertyPresentation::ListColumns:
							case TStockPropertyPresentation::ListItems:
							case TStockPropertyPresentation::ListGroups:
							case TStockPropertyPresentation::ListSpacing:
								if (const auto* V = std::get_if<TListDataEditValue>(&Input))
								{
									Add("Style", std::int64_t{ static_cast<int>(V->Style) });
									Add("ShowColumnHeaders", V->ShowColumnHeaders);
									Add("Columns", V->Columns);
									Add("Items", V->Items);
									Add("Groups", V->Groups);
									Add("SelectedKey", V->SelectedKey);
									Add("FocusedKey", V->FocusedKey);
									Add("IconSpacingWidth", std::int64_t{ V->IconSpacing ? V->IconSpacing->Width : -1 });
									Add("IconSpacingHeight", std::int64_t{ V->IconSpacing ? V->IconSpacing->Height : -1 });
								}
								break;
							default:
								return { {}, L"This presentation does not accept a dialog value." };
						}
						if (R.Values.empty())
							R.Error = L"The dialog candidate has the wrong value kind.";
						return R;
					});
			}

			TMetadataTextResult DoWithMember(const TPropertyDescriptor& Property, const TMetadataValue& Record, std::string_view Member,
				const TMetadataValue& Value) const override
			{
				return Detail::FrameworkCallback(
					[&]() -> TMetadataTextResult
					{
						if (Kind == TStockPropertyPresentation::NamedSet)
						{
							const auto Members = Property.GetSetMembers();
							const auto Found = std::ranges::find(Members, Member, &TPropertySetMember::Name);
							if (Found == Members.end())
								throw std::invalid_argument("Unknown set member.");
							const auto Bits = std::get<std::int64_t>(Record);
							return { TMetadataValue(std::get<bool>(Value) ? Bits | Found->Bit : Bits & ~Found->Bit), {} };
						}
						if (Kind == TStockPropertyPresentation::Pen || Kind == TStockPropertyPresentation::Brush)
						{
							const auto Assign = [&](auto Style) -> TMetadataTextResult
							{
								if (Member == "color")
									Style.Color = std::get<TColorValue>(Value);
								else
								{
									const auto N = std::get<std::int64_t>(Value);
									if (!std::in_range<int>(N))
										return { {}, L"Value exceeds the drawing style range." };
									if (Member == "style")
										Style.Style = static_cast<decltype(Style.Style)>(N);
									else if constexpr (std::is_same_v<decltype(Style), TPenValue>)
									{
										if (Member == "width")
											Style.Width = static_cast<int>(N);
										else if (Member == "mode")
											Style.Mode = static_cast<TPenMode>(N);
										else
											throw std::invalid_argument("Unknown pen member.");
									}
									else
										throw std::invalid_argument("Unknown brush member.");
								}
								try
								{
									if constexpr (std::is_same_v<decltype(Style), TPenValue>)
										Detail::ValidatePenValue(Style);
									else
										Detail::ValidateBrushValue(Style);
								}
								catch (const std::exception& E)
								{
									return { {}, Detail::Wide(E.what()) };
								}
								return { TMetadataValue(Style), {} };
							};
							if (Kind == TStockPropertyPresentation::Pen)
								return Assign(std::get<TPenValue>(Record));
							return Assign(std::get<TBrushValue>(Record));
						}
						if (Kind == TStockPropertyPresentation::Insets)
						{
							const auto* Number = std::get_if<std::int64_t>(&Value);
							if (!Number || *Number < 0 || !std::in_range<int>(*Number))
								return { {}, L"Enter a whole number from zero to 2147483647." };
							auto Insets = std::get<TInsets>(Record);
							if (Member == "left")
								Insets.Left = static_cast<int>(*Number);
							else if (Member == "top")
								Insets.Top = static_cast<int>(*Number);
							else if (Member == "right")
								Insets.Right = static_cast<int>(*Number);
							else if (Member == "bottom")
								Insets.Bottom = static_cast<int>(*Number);
							else
								throw std::invalid_argument("Unknown spacing member.");
							return { TMetadataValue(Insets), {} };
						}
						if (Kind != TStockPropertyPresentation::ScrollBar)
							throw std::logic_error("This stock presentation declares no record members.");
						auto Bar = std::get<TControlScrollBarValue>(Record);
						const auto Integer = [&](int& Field) -> std::wstring
						{
							const auto* V = std::get_if<std::int64_t>(&Value);
							if (!V)
								return L"This member requires a whole number.";
							if (!std::in_range<int>(*V))
								return L"The value exceeds the 32-bit range.";
							Field = static_cast<int>(*V);
							return {};
						};
						std::wstring Error;
						if (Member == "increment")
							Error = Integer(Bar.Increment);
						else if (Member == "margin")
							Error = Integer(Bar.Margin);
						else if (Member == "range")
							Error = Integer(Bar.Range);
						else if (Member == "tracking" || Member == "visible")
						{
							const auto* V = std::get_if<bool>(&Value);
							if (!V)
								return { {}, L"This member requires true or false." };
							(Member == "tracking" ? Bar.Tracking : Bar.Visible) = *V;
						}
						else
							throw std::invalid_argument("Unknown scroll bar member.");
						if (!Error.empty())
							return { {}, std::move(Error) };
						try
						{
							Detail::ValidateControlScrollBarValue(Bar);
						}
						catch (const std::out_of_range& Range)
						{
							return { {}, Detail::Wide(Range.what()) };
						}
						return { TMetadataValue(Bar), {} };
					});
			}
		};
	}

	TMetadataPresentationSource::~TMetadataPresentationSource() = default;
	TMetadataPropertyProvider::~TMetadataPropertyProvider() = default;

	TMetadataEditorContext TMetadataPropertyProvider::Prepare(const TMetadataPresentationSource& S, const TPropertyDescriptor& P) const
	{
		return Detail::ApplicationCallback(
			[&]
			{
				return DoPrepare(S, P);
			});
	}

	TMetadataPatchResult TMetadataPropertyProvider::Convert(const TPropertyDescriptor& P, const TPropertyDialogValue& V) const
	{
		return Detail::ApplicationCallback(
			[&]
			{
				return DoConvert(P, V);
			});
	}

	TMetadataTextResult TMetadataPropertyProvider::WithMember(
		const TPropertyDescriptor& P, const TMetadataValue& Record, std::string_view Member, const TMetadataValue& Value) const
	{
		return Detail::ApplicationCallback(
			[&]
			{
				return DoWithMember(P, Record, Member, Value);
			});
	}

	TMetadataTextResult TMetadataPropertyProvider::DoWithMember(
		const TPropertyDescriptor&, const TMetadataValue&, std::string_view, const TMetadataValue&) const
	{
		throw std::logic_error("This presentation declares no record members.");
	}

	std::shared_ptr<const TPropertyPresentation> StockPropertyPresentation(TStockPropertyPresentation Kind)
	{
		return std::make_shared<const TStockProvider>(Kind);
	}

	std::shared_ptr<const TPropertyPresentation> Detail::IntegerRangePresentation(std::string_view Min, std::string_view Max, std::string_view Step)
	{
		return std::make_shared<const TIntegerRangeProvider>(Min, Max, Step);
	}

	std::shared_ptr<const TPropertyPresentation> Detail::CheckedItemsPresentation()
	{
		static const auto Provider = std::make_shared<const TCheckedItemsProvider>();
		return Provider;
	}

	std::shared_ptr<const TPropertyPresentation> Detail::CheckedIndicesPresentation()
	{
		static const auto Provider = std::make_shared<const TCheckedItemsProvider>(true);
		return Provider;
	}

	std::shared_ptr<const TPropertyPresentation> Detail::SystemHeadingFontPresentation()
	{
		static const auto Heading = StockPropertyPresentation(TStockPropertyPresentation::Font);
		return Heading;
	}

	std::shared_ptr<const TPropertyPresentation> Detail::ContentColorPresentation(TSystemColor SemanticDefault)
	{
		return std::make_shared<const TContentColorProvider>(SemanticDefault);
	}

	TContentColorMetadata MakeContentColorMetadata(std::optional<TContentColorDefaults> Profile)
	{
		if (!Profile)
			throw std::invalid_argument("Content color metadata requires a class profile.");
		Detail::ValidateColorValue(TColorValue{ Profile->Background });
		Detail::ValidateColorValue(TColorValue{ Profile->Text });

		struct TAccess : TControl
		{
			using TControl::ContentColorProperty;
			using TControl::ContentColorGroup;
		};

		TContentColorMetadata Result;
		Result.Properties.push_back(TAccess::ContentColorProperty(false, Detail::ContentColorPresentation(Profile->Background)));
		Result.Properties.push_back(TAccess::ContentColorProperty(true, Detail::ContentColorPresentation(Profile->Text)));
		Result.Defaults = { { "BackgroundColor", TColorValue{ Profile->Background } }, { "TextColor", TColorValue{ Profile->Text } } };
		Result.Groups.push_back(TAccess::ContentColorGroup());
		return Result;
	}

	TMetadataValue MetadataValue(const TPropertyValue& V)
	{
		return std::visit(
			[](const auto& Value) -> TMetadataValue
			{
				if constexpr (std::is_same_v<std::decay_t<decltype(Value)>, TComponentRef<TComponent>>)
					throw std::invalid_argument("Reference presentation requires explicit adapter labels and tokens.");
				else
					return Value;
			},
			V);
	}

	std::wstring MetadataValueText(const TMetadataValue& V)
	{
		return std::visit(
			[](const auto& Value) -> std::wstring
			{
				using T = std::decay_t<decltype(Value)>;
				if constexpr (std::same_as<T, TTrendSeries>)
					return std::to_wstring(Value.size()) + L" series";
				else if constexpr (std::same_as<T, TOptionalTrendReferenceLine>)
					return Value ? (Value->Label.empty() ? L"Reference line" : Value->Label) : L"None";
				else if constexpr (std::same_as<T, TTrendScale>)
					return Value.Mode == TTrendScaleMode::Fixed ? L"Fixed" : L"Automatic";
				else if constexpr (std::is_same_v<T, TDataGridColumns> || std::is_same_v<T, THeaderSections> ||
					std::is_same_v<T, TGestureDefinitions>)
					return std::to_wstring(Value.GetCount()) + L" entries";
				else if constexpr (std::is_same_v<T, TValueItemProps>)
					return std::to_wstring(Value.GetCount()) + L" keys";
				else if constexpr (std::is_same_v<T, TGridTracks>)
					return std::to_wstring(Value.GetCount()) + L" tracks";
				else if constexpr (std::is_same_v<T, TComboExItems>)
					return std::to_wstring(Value.GetCount()) + L" items";
				else if constexpr (std::is_same_v<T, std::string>)
					return Detail::Wide(Value);
				else if constexpr (std::is_same_v<T, std::wstring>)
					return Value;
				else if constexpr (std::is_same_v<T, std::int64_t>)
					return std::to_wstring(Value);
				else if constexpr (std::is_same_v<T, bool>)
					return Value ? L"true" : L"false";
				else if constexpr (std::is_same_v<T, TMetadataReferenceValue>)
					return Value.Label;
				else if constexpr (std::is_same_v<T, TAccessibleText>)
				{
					if (std::holds_alternative<TAutomaticAccessibleText>(Value))
						return L"Auto";
					return L"Explicit: " + MetadataDisplayText(std::get<TExplicitAccessibleText>(Value).Text);
				}
				else if constexpr (std::is_same_v<T, TAccessibleRole>)
					return Detail::Wide(Detail::AccessibleRoleName(Value));
				else if constexpr (std::is_same_v<T, TCivilPropertyValue>)
				{
					if (std::holds_alternative<TCivilAutomatic>(Value))
						return L"Current local date/time";
					if (std::holds_alternative<TCivilSameAsStart>(Value))
						return L"Same as start";
					return Detail::Wide(FormatCivilValue(Value));
				}
				else if constexpr (std::is_same_v<T, TFontValue>)
				{
					return std::visit(
						[](const auto& Font) -> std::wstring
						{
							using F = std::decay_t<decltype(Font)>;
							if constexpr (std::same_as<F, TParentFont>)
								return L"Parent";
							else if constexpr (std::same_as<F, TSystemMessageFont>)
								return L"System message font";
							else
							{
								auto Points = std::to_wstring(Font.PointSize64 / 64);
								if (const auto Fraction = Font.PointSize64 % 64)
								{
									auto Decimal = std::to_wstring(1000000 + Fraction * 15625).substr(1);
									while (Decimal.back() == L'0')
										Decimal.pop_back();
									Points += L"." + Decimal;
								}
								return Font.Family + L"; " + Points + L" pt; weight " + std::to_wstring(Font.Weight) +
									(Font.Italic ? L"; italic" : L"") + (Font.Underline ? L"; underline" : L"") +
									(Font.StrikeOut ? L"; strikeout" : L"");
							}
						},
						Value);
				}
				else if constexpr (std::is_same_v<T, TColorValue>)
				{
					return std::visit(
						[](const auto& Color) -> std::wstring
						{
							using C = std::decay_t<decltype(Color)>;
							if constexpr (std::same_as<C, TParentColor>)
								return L"Parent";
							else if constexpr (std::same_as<C, TSystemColor>)
								return L"System: " + Detail::Wide(Detail::SystemColorName(Color));
							else
							{
								const auto Hex = Detail::RgbColorHex(Color);
								return std::wstring(Hex.begin(), Hex.end());
							}
						},
						Value);
				}
				else if constexpr (std::is_same_v<T, TPenValue>)
				{
					return L"Pen; width " + std::to_wstring(Value.Width) + L"; style " + std::to_wstring(static_cast<int>(Value.Style)) + L"; mode " +
						std::to_wstring(static_cast<int>(Value.Mode));
				}
				else if constexpr (std::is_same_v<T, TBrushValue>)
				{
					return L"Brush; style " + std::to_wstring(static_cast<int>(Value.Style));
				}
				else if constexpr (std::is_same_v<T, TInsets>)
				{
					return std::to_wstring(Value.Left) + L", " + std::to_wstring(Value.Top) + L", " + std::to_wstring(Value.Right) + L", " +
						std::to_wstring(Value.Bottom);
				}
				else if constexpr (std::is_same_v<T, TControlScrollBarValue>)
				{
					return L"Increment " + std::to_wstring(Value.Increment) + L"; margin " + std::to_wstring(Value.Margin) + L"; range " +
						std::to_wstring(Value.Range) + (Value.Tracking ? L"; tracking" : L"") + (Value.Visible ? L"" : L"; hidden");
				}
				else if constexpr (std::is_same_v<T, TIndexSet>)
				{
					std::wstring Text;
					for (const auto Index : Value.GetValues())
					{
						if (!Text.empty())
							Text += L",";
						Text += std::to_wstring(Index);
					}
					return Text;
				}
				else if constexpr (std::is_same_v<T, TControlGeometry>)
				{
					return std::visit(
						[](const auto& Geometry) -> std::wstring
						{
							using G = std::decay_t<decltype(Geometry)>;
							if constexpr (std::same_as<G, TChildGeometry>)
							{
								const auto Dimension = [](const std::optional<int>& V)
								{
									return V ? std::to_wstring(*V) : std::wstring(L"auto");
								};
								return L"(" + std::to_wstring(Geometry.Position.X) + L", " + std::to_wstring(Geometry.Position.Y) + L"), " +
									Dimension(Geometry.Width) + L" × " + Dimension(Geometry.Height);
							}
							else if constexpr (std::same_as<G, TFormGeometry>)
								return L"Desktop (" + std::to_wstring(Geometry.DesktopPosition.X) + L", " +
									std::to_wstring(Geometry.DesktopPosition.Y) + L"), client " + std::to_wstring(Geometry.ClientSize.Width) +
									L" × " + std::to_wstring(Geometry.ClientSize.Height);
							else
								return L"Managed by parent";
						},
						Value);
				}
				else
				{
					const wchar_t* Unit = L" items";
					if constexpr (std::is_same_v<T, TImageCollection>)
						Unit = L" images";
					if constexpr (std::is_same_v<T, TStatusBarPanelCollection>)
						Unit = L" panels";
					if constexpr (std::is_same_v<T, TListColumnCollection>)
						Unit = L" columns";
					if constexpr (std::is_same_v<T, TListGroupCollection>)
						Unit = L" groups";
					if constexpr (std::is_same_v<T, TFileDialogFilterCollection>)
						Unit = L" filters";
					return std::to_wstring(Value.GetCount()) + Unit;
				}
			},
			V);
	}

	std::wstring MetadataDisplayText(std::wstring_view Text)
	{
		std::wstring R;
		for (std::size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = Text[I];
			if (C == L'\r' || C == L'\n')
			{
				R += L" ⏎ ";
				if (C == L'\r' && I + 1 < Text.size() && Text[I + 1] == L'\n')
					++I;
			}
			else if (C == 0)
				R += L"\\u0000";
			else
				R += C;
		}
		return R;
	}

	namespace
	{
		// A reference differs from its default when it names a component; other values
		// compare with the class default, and a value without a default is not marked.
		bool DiffersFromDefault(const TMetadataValue& Value, const TPropertyValue* Default)
		{
			if (const auto* Reference = std::get_if<TMetadataReferenceValue>(&Value))
				return !Reference->Token.empty();
			if (!Default)
				return false;
			return !SameValue(Value, MetadataValue(*Default));
		}

		// Color rows show a swatch of the color, a parent color resolved through the
		// editor context. Pictures and image indexes show their image.
		void Preview(TPropertyGridRow& Row, const TMetadataValue& Value, const TMetadataEditorContext& Context)
		{
			if (const auto* Color = std::get_if<TColorValue>(&Value))
			{
				Row.Preview = TPropertyPreview::Color;
				Row.PreviewColor = *Color;
				if (std::holds_alternative<TParentColor>(*Color) && Context.ColorOptions)
				{
					if (Context.ColorOptions->ParentColor)
						Row.PreviewColor = *Context.ColorOptions->ParentColor;
					else if (Context.ColorOptions->SemanticDefault)
						Row.PreviewColor = *Context.ColorOptions->SemanticDefault;
				}
				return;
			}
			if (!Context.ImageOptions)
				return;
			const auto& Options = *Context.ImageOptions;
			if (const auto* Picture = std::get_if<TImageCollection>(&Value); Picture && Options.CanonicalPicture)
			{
				Row.Preview = TPropertyPreview::Image;
				if (Picture->GetCount())
					Row.PreviewImage = Detail::PicturePreview(Picture->GetAsset(0));
			}
			else if (std::holds_alternative<std::int64_t>(Value))
			{
				Row.Preview = TPropertyPreview::Image;
				const auto Index = Options.SelectedIndex;
				if (Index >= 0 && static_cast<std::size_t>(Index) < Options.Images.GetCount())
					Row.PreviewImage = Options.Images.GetAsset(static_cast<std::size_t>(Index));
			}
		}
	}

	TMetadataObjectSnapshot CaptureMetadataRows(const TMetadataPresentationSource& Source, TMetadataRowPolicy Policy)
	{
		TMetadataObjectSnapshot R{ &Source.GetType(), {} };
		for (const auto* P : R.Type->GetEffectiveProperties())
		{
			if (Policy == TMetadataRowPolicy::Document && P->GetRole() == TPropertyRole::RuntimeOnly)
				continue;
			if (Policy == TMetadataRowPolicy::Document && P->GetRole() == TPropertyRole::Structural && P->GetName() != "Name" &&
				P->GetName() != "Owner" && P->GetName() != "Parent")
				continue;
			TMetadataPropertySnapshot V{ P, ReadValue(Source, P->GetName()), {}, {} };
			if (const auto* Provider = P->GetMetadataProvider())
				V.Context = Provider->Prepare(Source, *P);
			else if (P->GetChoices().empty() &&
				!std::visit(
					[](const auto& Value)
					{
						using T = std::decay_t<decltype(Value)>;
						return std::is_same_v<T, std::string> || std::is_same_v<T, std::wstring> || std::is_same_v<T, std::int64_t> ||
							std::is_same_v<T, bool> || std::is_same_v<T, TMetadataReferenceValue> || std::is_same_v<T, TControlGeometry> ||
							std::is_same_v<T, TIndexSet>;
					},
					V.Value))
				V.Context.ReadOnlyReason = L"This value has no declared editor context.";
			R.Properties.push_back(std::move(V));
		}
		return R;
	}

	TMetadataRows::TMetadataRows(std::span<const TMetadataObjectSnapshot> Objects, TMetadataRowOptions Options)
	{
		const auto ReferenceChoices = Options.ReferenceChoices;
		if (Objects.empty())
			return;
		for (const auto& First : Objects.front().Properties)
		{
			const auto& P = *First.Property;
			const auto Name = P.GetName();
			if (First.Context.Hidden)
				continue;
			if (Options.Policy == TMetadataRowPolicy::Document)
			{
				if (P.GetRole() == TPropertyRole::RuntimeOnly || (Name == "Name" && Objects.size() > 1))
					continue;
				if (P.GetRole() == TPropertyRole::Structural && Name != "Name" && Name != "Parent" && Name != "Owner")
					continue;
			}
			std::vector<const TMetadataPropertySnapshot*> Members;
			for (const auto& Object : Objects)
			{
				const auto* Current = Property(Object, Name);
				if (!Current || Current->Context.Hidden || !Compatible(P, *Current->Property) || Current->Context.Name != First.Context.Name)
					break;
				Members.push_back(Current);
			}
			if (Members.size() != Objects.size())
				continue;
			TMetadataRowPlan Plan;
			Plan.Property_ = &P;
			Plan.Context_ = First.Context;
			auto& Row = Plan.Row_;
			if (First.Context.DisplayName.empty())
			{
				// Logical sizes are stored under names ending in 96; the inspector shows the plain name.
				Row.Name = Detail::Wide(First.Context.Name.empty() ? Name : First.Context.Name);
			}
			else
				Row.Name = First.Context.DisplayName;
			Row.Key =
				"property:" + std::string(Options.Policy == TMetadataRowPolicy::Document && !First.Context.Name.empty() ? First.Context.Name : Name);
			Row.Description = P.GetDescription();
			Row.Value = MetadataValueText(First.Value);
			if (const auto* Civil = std::get_if<TCivilPropertyValue>(&First.Value))
			{
				const bool Automatic = std::holds_alternative<TCivilAutomatic>(*Civil);
				if (P.GetName() == "Date" && Automatic)
					Row.Value = L"Today";
				else if (P.GetName() == "Time")
				{
					if (Automatic)
						Row.Value = L"Current local time";
					else if (std::holds_alternative<TCivilDateTime>(*Civil))
						Row.Value = Detail::Wide(FormatCivilValue(*Civil).substr(11));
				}
			}
			if (P.GetKind() == TValueKind::Boolean)
			{
				Row.Editor = TPropertyEditorKind::Choice;
				Row.Choices.emplace_back(L"false", L"false");
				Row.Choices.emplace_back(L"true", L"true");
			}
			if (const auto* Ref = std::get_if<TMetadataReferenceValue>(&First.Value))
			{
				Row.Editor = TPropertyEditorKind::Reference;
				Row.Choices = Ref->Choices;
				Row.ChoiceToken = Ref->Token;
			}
			if (!P.GetChoices().empty())
			{
				Row.Editor = TPropertyEditorKind::Choice;
				Row.Choices.clear();
				for (const auto& C : P.GetChoices())
				{
					const auto V = MetadataValue(C.Value);
					const bool Shared = std::all_of(Members.begin(), Members.end(),
						[&](const auto* M)
						{
							const auto Choices = M->Property->GetChoices();
							return std::any_of(Choices.begin(), Choices.end(),
								[&](const auto& Other)
								{
									return SameValue(V, MetadataValue(Other.Value));
								});
						});
					if (Shared)
						Row.Choices.emplace_back(C.Label, MetadataValueText(V));
					if (SameValue(V, First.Value))
						Row.Value = C.Label;
				}
			}
			if (First.Context.Editor)
				Row.Editor = *First.Context.Editor;
			if (First.Context.Choices)
				Row.Choices = *First.Context.Choices;
			if (First.Context.DialogValue)
				Row.DialogValue = *First.Context.DialogValue;
			if (First.Context.DisplayValue)
				Row.Value = *First.Context.DisplayValue;
			if (!First.Context.Description.empty())
				Row.Description += L"\n" + First.Context.Description;
			const bool DeferredReference =
				ReferenceChoices == TMetadataRowOptions::TReferenceChoices::OnDemand && Row.Editor == TPropertyEditorKind::Reference;
			if (DeferredReference)
				Row.Choices.clear();
			for (std::size_t I = 0; I < Members.size(); ++I)
			{
				const auto& M = *Members[I];
				if (Plan.Context_.CivilLimits && M.Context.CivilLimits)
				{
					auto& Limits = *Plan.Context_.CivilLimits;
					if (M.Context.CivilLimits->Role == TCivilEditorRole::SameAsStart)
						Limits.Role = TCivilEditorRole::SameAsStart;
					if (M.Context.CivilLimits->Role == TCivilEditorRole::Bound && Limits.Role == TCivilEditorRole::Date)
						Limits.Role = TCivilEditorRole::Bound;
					Limits.Min = std::max(Limits.Min, M.Context.CivilLimits->Min);
					Limits.Max = std::min(Limits.Max, M.Context.CivilLimits->Max);
				}
				if (Plan.Context_.FontOptions)
				{
					auto& Styles = Plan.Context_.FontOptions->Styles;
					const auto Other = M.Context.FontOptions ? M.Context.FontOptions->Styles : TFontStyleSummary{};
					for (const auto Member :
						{ &TFontStyleSummary::Bold, &TFontStyleSummary::Italic, &TFontStyleSummary::Underline, &TFontStyleSummary::StrikeOut })
						if (Styles.*Member != Other.*Member)
							(Styles.*Member).reset();
				}
				if (Plan.Context_.FontOptions &&
					(!M.Context.FontOptions || Plan.Context_.FontOptions->InheritedFont != M.Context.FontOptions->InheritedFont))
					Plan.Context_.FontOptions->InheritedFont.reset();
				if (Plan.Context_.ColorOptions)
				{
					auto& C = *Plan.Context_.ColorOptions;
					if (!M.Context.ColorOptions || C.ParentColor != M.Context.ColorOptions->ParentColor)
						C.ParentColor.reset();
					if (!M.Context.ColorOptions || C.SemanticDefault != M.Context.ColorOptions->SemanticDefault)
						C.SemanticDefault.reset();
				}
				Row.Mixed = Row.Mixed || !SameValue(First.Value, M.Value) ||
					(Row.Editor == TPropertyEditorKind::Dialog && First.Context.DialogValue != M.Context.DialogValue);
				if (M.Property->IsReadOnly())
					ReadOnly(Row, L"Metadata declares this property read-only.");
				if (M.Property->GetRole() != TPropertyRole::PersistentValue && !(Options.Policy == TMetadataRowPolicy::Document && Name == "Name"))
					ReadOnly(Row,
						M.Property->GetRole() == TPropertyRole::Structural ? L"Structural properties are read-only."
																		   : L"Runtime context is read-only.");
				if (Options.Policy == TMetadataRowPolicy::Runtime && !HasPreparedWrite(Objects[I], *M.Property))
					ReadOnly(Row, L"This property has no prepared-write provider.");
				ReadOnly(Row, M.ReadOnlyReason);
				ReadOnly(Row, M.Context.ReadOnlyReason);
				if (M.Context.SingleSelection && Objects.size() > 1 && First.Context.Members.empty())
					ReadOnly(
						Row, M.Context.RemapImageSource ? L"Select one Image List to edit Images." : L"Select one component to use this editor.");
				if (!DeferredReference && (Row.Editor == TPropertyEditorKind::Choice || Row.Editor == TPropertyEditorKind::Reference))
				{
					const auto* Ref = std::get_if<TMetadataReferenceValue>(&M.Value);
					const auto* Choices = M.Context.Choices ? &*M.Context.Choices : Ref ? &Ref->Choices : nullptr;
					if (Choices)
						std::erase_if(Row.Choices,
							[&](const auto& C)
							{
								return std::none_of(Choices->begin(), Choices->end(),
									[&](const auto& Other)
									{
										return C.Token == Other.Token;
									});
							});
				}
			}
			if (Row.Editor == TPropertyEditorKind::Reference)
			{
				Row.UnlistedReference = (ReferenceChoices == TMetadataRowOptions::TReferenceChoices::Prepared || !Row.Choices.empty()) &&
					std::none_of(Row.Choices.begin(), Row.Choices.end(),
						[&](const auto& C)
						{
							return C.Token == Row.ChoiceToken;
						});
				for (const auto& C : Row.Choices)
					if (C.Token == Row.ChoiceToken)
					{
						Row.Value = C.Label;
						break;
					}
			}
			if ((Row.Editor == TPropertyEditorKind::Choice ||
					(Row.Editor == TPropertyEditorKind::Reference &&
						(ReferenceChoices == TMetadataRowOptions::TReferenceChoices::Prepared || Row.ReadOnly))) &&
				Row.Choices.empty())
			{
				ReadOnly(Row, L"No common valid choices are available.");
				Row.Editor = TPropertyEditorKind::Text;
			}
			if (Row.Editor == TPropertyEditorKind::Text && !SingleLine(Row.Value))
			{
				const auto Text = Row.Value;
				Row.Value = MetadataDisplayText(Text);
				const bool TextKind = P.GetKind() == TValueKind::String || P.GetKind() == TValueKind::Utf16String;
				const bool Multiline = Text.find_first_of(L"\r\n") != std::wstring::npos;
				const bool LinesAllowed = P.GetTextLines() == TTextLines::Multiple;
				if (TextKind && Multiline && LinesAllowed && Text.find(L'\0') == std::wstring::npos)
				{
					// Multi-line text opens the string list editor, one line per item.
					Plan.LineBreak_ = Text.find(L"\r\n") != std::wstring::npos ? L"\r\n" : L"\n";
					std::vector<std::wstring_view> Lines;
					std::wstring_view Rest(Text);
					for (auto Break = Rest.find(Plan.LineBreak_); Break != std::wstring_view::npos; Break = Rest.find(Plan.LineBreak_))
					{
						Lines.push_back(Rest.substr(0, Break));
						Rest.remove_prefix(Break + Plan.LineBreak_.size());
					}
					Lines.push_back(Rest);
					Row.Editor = TPropertyEditorKind::Dialog;
					Row.DialogValue = TStringList(Lines);
				}
				else
					ReadOnly(Row, L"This text cannot be edited in the inspector.");
			}
			if (Row.Mixed && Row.Editor == TPropertyEditorKind::Dialog)
			{
				if (P.GetKind() == TValueKind::StatusBarPanelCollection)
					Row.Value = L"(mixed panels)";
				else if (P.GetKind() == TValueKind::ImageCollection)
					Row.Value = L"(mixed images)";
				else if (P.GetKind() == TValueKind::Utf16StringList)
					Row.Value = L"(mixed items)";
			}
			Row.Category = std::wstring(PropertyCategoryName(P.GetCategory()));
			const auto* Default = Objects.front().Type->FindDefault(Name);
			if (!Row.Mixed)
				Row.NonDefault = DiffersFromDefault(First.Value, Default);
			Preview(Row, First.Value, Plan.Context_);
			if (P.GetKind() == TValueKind::Geometry)
			{
				std::vector<TMetadataRowPlan> Fields;
				const auto* DefaultGeometry = Default ? std::get_if<TControlGeometry>(Default) : nullptr;
				const auto& Geometry = std::get<TControlGeometry>(First.Value);
				const std::span<const TGeometryFieldInfo> Definitions = std::holds_alternative<TChildGeometry>(Geometry)
					? std::span<const TGeometryFieldInfo>(ChildGeometryFields)
					: std::holds_alternative<TFormGeometry>(Geometry) ? std::span<const TGeometryFieldInfo>(FormGeometryFields)
																	  : std::span<const TGeometryFieldInfo>{};
				for (const auto& F : Definitions)
				{
					if (!std::all_of(Members.begin(), Members.end(),
							[&](const auto* M)
							{
								return std::get<TControlGeometry>(M->Value).index() == Geometry.index();
							}))
						break;
					const auto Value = GeometryFieldValue(Geometry, F.Key);
					if (!std::all_of(Members.begin(), Members.end(),
							[&](const auto* M)
							{
								return GeometryFieldValue(std::get<TControlGeometry>(M->Value), F.Key).has_value() == Value.has_value();
							}))
						continue;
					auto Field = Plan;
					auto& R = Field.Row_;
					Field.GeometryField_ = F.Key;
					Field.Geometries_.reserve(Members.size());
					R.Key = Row.Key + "." + std::string(F.Key);
					R.Parent = Row.Key;
					R.Name = F.Label;
					R.Editor = TPropertyEditorKind::Text;
					R.Value = Value ? std::to_wstring(*Value) : L"Intrinsic";
					R.Mixed = false;
					R.Description = F.Pixels ? L"Position of the form on the desktop, in pixels."
						: Value              ? L"Position and size in the parent's client area."
											 : std::wstring{};
					for (const auto* M : Members)
					{
						const auto G = std::get<TControlGeometry>(M->Value);
						Field.Geometries_.push_back(G);
						R.Mixed = R.Mixed || GeometryFieldValue(G, F.Key) != Value;
					}
					if (!Value)
						ReadOnly(R, L"The control sets this size itself.");
					R.NonDefault = !R.Mixed && Value && DefaultGeometry && GeometryFieldValue(*DefaultGeometry, F.Key) != Value;
					Fields.push_back(std::move(Field));
				}
				Row.Editor = TPropertyEditorKind::Parent;
				Row.ReadOnly = true;
				Rows_.push_back(std::move(Plan));
				for (auto& Field : Fields)
					Rows_.push_back(std::move(Field));
			}
			else if (!First.Context.Members.empty())
			{
				// One level of record members. A member row exists only when every
				// selected object declares the same label and value kind for that key.
				// Keep the full member list on the parent, never a copy on each child.
				std::vector<TMetadataRowPlan> Fields;
				for (const auto& Member : First.Context.Members)
				{
					std::vector<const TMetadataRecordMember*> Values;
					Values.reserve(Members.size());
					Values.push_back(&Member);
					for (std::size_t I = 1; I < Members.size(); ++I)
					{
						const auto* M = Members[I];
						const auto At = std::find_if(M->Context.Members.begin(), M->Context.Members.end(),
							[&](const auto& Other)
							{
								return Other.Key == Member.Key;
							});
						if (At == M->Context.Members.end() || At->Value.index() != Member.Value.index() || At->Label != Member.Label)
							break;
						Values.push_back(&*At);
					}
					if (Values.size() != Members.size())
						continue;
					TMetadataRowPlan Field;
					Field.Property_ = &P;
					auto& R = Field.Row_;
					R.Category = Row.Category;
					R.NonDefault = Row.NonDefault;
					R.ReadOnly = Row.ReadOnly;
					Field.MemberKey_ = Member.Key;
					Field.Records_.reserve(Members.size());
					for (const auto* M : Members)
						Field.Records_.push_back(M->Value);
					R.Key = Row.Key + "." + Member.Key;
					R.Parent = Row.Key;
					R.Name = Member.Label;
					R.Description = Member.Description;
					R.Value = MetadataValueText(Member.Value);
					if (const auto* Color = std::get_if<TColorValue>(&Member.Value))
					{
						R.Editor = TPropertyEditorKind::Dialog;
						R.DialogValue = *Color;
						R.Preview = TPropertyPreview::Color;
						R.PreviewColor = *Color;
						Field.Context_.DialogValue = *Color;
					}
					else if (!Member.Choices.empty())
					{
						R.Editor = TPropertyEditorKind::Choice;
						R.Choices = Member.Choices;
						R.ChoiceToken = R.Value;
						for (const auto& Choice : R.Choices)
							if (Choice.Token == R.ChoiceToken)
								R.Value = Choice.Label;
					}
					else if (std::holds_alternative<bool>(Member.Value))
					{
						R.Editor = TPropertyEditorKind::Choice;
						R.Choices.emplace_back(L"false", L"false");
						R.Choices.emplace_back(L"true", L"true");
					}
					else
						R.Editor = TPropertyEditorKind::Text;
					for (const auto* V : Values)
						R.Mixed = R.Mixed || V->Value != Member.Value;
					Fields.push_back(std::move(Field));
				}
				Row.HasMembers = !Fields.empty();
				if (Objects.size() > 1 &&
					std::ranges::any_of(Members,
						[](const auto* M)
						{
							return M->Context.SingleSelection;
						}))
					ReadOnly(Row, L"Select one component to use this editor.");
				if (Row.Editor != TPropertyEditorKind::Dialog)
				{
					Row.Editor = TPropertyEditorKind::Parent;
					if (Options.Policy != TMetadataRowPolicy::Runtime || P.GetSetMembers().empty() || P.GetKind() != TValueKind::Integer)
						Row.ReadOnly = true;
					else
						Row.Value = MetadataValueText(First.Value);
				}
				Rows_.push_back(std::move(Plan));
				for (auto& Field : Fields)
					Rows_.push_back(std::move(Field));
			}
			else
				Rows_.push_back(std::move(Plan));
		}
		if (Options.Groups)
		{
			std::vector<TMetadataRowPlan> Ordered;
			for (const auto* G : Objects.front().Type->GetEffectiveGroups())
			{
				TMetadataRowPlan Header;
				Header.Row_.Key = "group:" + std::string(G->GetName());
				Header.Row_.Name = G->GetName() == "ImageData" ? L"Image Profile" : Detail::Wide(G->GetName());
				Header.Row_.Editor = TPropertyEditorKind::Parent;
				Header.Row_.ReadOnly = true;
				const auto Key = Header.Row_.Key;
				const auto Begin = Ordered.size();
				Ordered.push_back(std::move(Header));
				for (auto& Row : Rows_)
					if (Row.Property_ && std::find(G->GetMembers().begin(), G->GetMembers().end(), Row.Property_->GetName()) != G->GetMembers().end())
					{
						if (Row.Row_.Parent.empty())
							Row.Row_.Parent = Key;
						Ordered.push_back(std::move(Row));
						Row.Property_ = nullptr;
					}
				if (Ordered.size() == Begin + 1)
					Ordered.pop_back();
			}
			for (auto& Row : Rows_)
				if (Row.Property_)
					Ordered.push_back(std::move(Row));
			Rows_ = std::move(Ordered);
		}
	}

	const TMetadataRowPlan* TMetadataRows::Find(std::string_view Key) const noexcept
	{
		for (const auto& R : Rows_)
			if (R.Row_.Key == Key)
				return &R;
		return nullptr;
	}

	TMetadataPatchResult TMetadataRows::ConvertDialog(std::string_view Key, const TPropertyDialogValue& Value, std::size_t ObjectIndex) const
	{
		const auto* Plan = Find(Key);
		if (!Plan || !Plan->Property_ || Plan->Row_.ReadOnly || Plan->Row_.Editor != TPropertyEditorKind::Dialog)
			return { {}, L"The dialog property is unavailable or read-only." };
		if (Value.index() != Plan->Row_.DialogValue.index())
			return { {}, L"The dialog candidate has the wrong value kind." };
		if (const auto* Candidate = std::get_if<TCheckedItemsEditValue>(&Value))
		{
			const auto& Original = std::get<TCheckedItemsEditValue>(Plan->Row_.DialogValue);
			if (Original.SelectedIndices.has_value() != Candidate->SelectedIndices.has_value() || Original.AllowGrayed != Candidate->AllowGrayed ||
				(!Candidate->SelectedIndices && Candidate->GrayedIndices.GetCount()))
				return { {}, L"The checked-items editor mode changed." };
		}
		if (const auto* Image = std::get_if<TImageListEditValue>(&Value); Image && Plan->Context_.ImageOptions)
		{
			const auto& Options = *Plan->Context_.ImageOptions;
			try
			{
				Detail::RequireEditableImageProfile(*Image, Options.ProfileEditable, Options.SourceSize, Options.DisplaySize, Options.Depth);
			}
			catch (const TImageError& Error)
			{
				return { {}, Detail::Wide(Error.what()) };
			}
		}
		if (!Plan->LineBreak_.empty())
		{
			const auto& Lines = std::get<TStringList>(Value);
			std::wstring Text;
			for (std::size_t I = 0; I < Lines.GetCount(); ++I)
			{
				if (I)
					Text += Plan->LineBreak_;
				Text += Lines.GetItem(I);
			}
			try
			{
				if (Plan->Property_->GetKind() == TValueKind::String)
					return { { { std::string(Plan->Property_->GetName()), Detail::Utf8(Text) } }, {} };
			}
			catch (const std::invalid_argument&)
			{
				return { {}, L"Enter valid Unicode text." };
			}
			return { { { std::string(Plan->Property_->GetName()), std::move(Text) } }, {} };
		}
		if (const auto* Provider = Plan->Property_->GetMetadataProvider())
		{
			if (Plan->IsRecordMember())
			{
				const auto& Record = Plan->Records_.at(ObjectIndex);
				auto Result = Provider->WithMember(*Plan->Property_, Record, Plan->MemberKey_, std::get<TColorValue>(Value));
				if (!Result.Value)
					return { {}, Result.Error };
				if (const auto* Pen = std::get_if<TPenValue>(&*Result.Value))
					return { { { std::string(Plan->Property_->GetName()), *Pen } }, {} };
				return { { { std::string(Plan->Property_->GetName()), std::get<TBrushValue>(*Result.Value) } }, {} };
			}
			auto R = Provider->Convert(*Plan->Property_, Value);
			const auto Outcomes = (!R.Values.empty() ? 1 : 0) + (!R.Error.empty() ? 1 : 0) + (R.ImageRemap ? 1 : 0);
			if (Outcomes != 1 || (R.Error.empty() && static_cast<bool>(R.ImageRemap) != Plan->Context_.RemapImageSource))
				throw std::logic_error("Dialog provider must return one matching typed operation or refusal reason.");
			return R;
		}
		throw std::logic_error("The collection has no declared dialog conversion.");
	}

	TMetadataTextResult TMetadataRows::Convert(std::string_view Key, std::wstring_view Text, std::span<const TMetadataChoice> Choices,
		std::optional<std::size_t> Choice, std::size_t ObjectIndex) const
	{
		const auto* Plan = Find(Key);
		if (!Plan || !Plan->Property_ || Plan->Row_.ReadOnly)
			return { {}, L"The property is unavailable or read-only." };
		const auto& Row = Plan->Row_;
		const auto Kind = Plan->Property_->GetKind();
		if (Row.Editor == TPropertyEditorKind::Dialog)
			return { {}, L"This property requires its typed dialog." };
		if (Choice)
		{
			if (*Choice >= Choices.size())
				return { {}, L"The selected choice is unavailable." };
			Text = Choices[*Choice].Token;
		}
		if (Kind == TValueKind::ComponentReference)
		{
			for (const auto& C : Choices)
				if (C.Token == Text)
					return { TMetadataReferenceValue{ C.Label, C.Token, {} }, {} };
			return { {}, L"The selected reference is unavailable." };
		}
		if (Row.Editor == TPropertyEditorKind::Choice &&
			std::none_of(Choices.begin(), Choices.end(),
				[&](const auto& C)
				{
					return C.Token == Text;
				}))
			return { {}, L"The selected choice is unavailable." };
		if (Row.Editor == TPropertyEditorKind::Choice && !Plan->Property_->GetChoices().empty())
		{
			for (const auto& Declared : Plan->Property_->GetChoices())
			{
				auto Value = MetadataValue(Declared.Value);
				if (MetadataValueText(Value) == Text)
					return { std::move(Value), {} };
			}
			return { {}, L"The selected choice is unavailable." };
		}
		const auto WithMember = [&](TMetadataValue Value) -> TMetadataTextResult
		{
			if (ObjectIndex >= Plan->Records_.size())
				return { {}, L"The selected record is unavailable." };
			const auto& Record = Plan->Records_[ObjectIndex];
			const auto* Provider = Plan->Property_->GetMetadataProvider();
			if (!Provider)
				throw std::logic_error("Record members require their declaring provider.");
			auto Result = Provider->WithMember(*Plan->Property_, Record, Plan->MemberKey_, Value);
			if (Result.Value.has_value() == !Result.Error.empty() || (Result.Value && Result.Value->index() != Record.index()))
				throw std::logic_error("A record member provider must return one record of its kind or a refusal reason.");
			return Result;
		};
		const bool BooleanMember =
			Plan->IsRecordMember() && Row.Editor == TPropertyEditorKind::Choice && !Choices.empty() && Choices.front().Token == L"false";
		if ((Kind == TValueKind::Integer && !BooleanMember) || !Plan->GeometryField_.empty() || (Plan->IsRecordMember() && !BooleanMember))
		{
			const auto Error = Row.Name + L": enter a whole decimal integer without spaces.";
			if (Text.empty())
				return { {}, Error };
			std::string Bytes;
			try
			{
				Bytes = Detail::Utf8(Text);
			}
			catch (const std::invalid_argument&)
			{
				return { {}, Row.Name + L": enter valid Unicode text." };
			}
			std::int64_t V = 0;
			const auto Parsed = std::from_chars(Bytes.data(), Bytes.data() + Bytes.size(), V);
			if (Parsed.ec != std::errc{} || Parsed.ptr != Bytes.data() + Bytes.size())
				return { {}, Error };
			if (Plan->IsRecordMember())
				return WithMember(TMetadataValue(V));
			if (!Plan->GeometryField_.empty())
			{
				if (!std::in_range<int>(V))
					return { {}, Row.Name + L": value exceeds the 32-bit geometry range." };
				if (ObjectIndex >= Plan->Geometries_.size())
					return { {}, L"The selected geometry is unavailable." };
				try
				{
					return { TMetadataValue(WithGeometryField(Plan->Geometries_[ObjectIndex], Plan->GeometryField_, static_cast<int>(V))), {} };
				}
				catch (const std::out_of_range&)
				{
					return { {}, Row.Name + L": geometry extents or edges exceed their valid range." };
				}
				catch (const std::invalid_argument&)
				{
					return { {}, Row.Name + L": this geometry field is not authored." };
				}
			}
			return { TMetadataValue(V), {} };
		}
		if (Kind == TValueKind::IndexSet && !BooleanMember)
		{
			const auto Error = L"Enter ascending unique zero-based indices separated by commas, or empty text.";
			std::vector<std::size_t> Values;
			while (!Text.empty())
			{
				const auto Comma = Text.find(L',');
				const auto Part = Text.substr(0, Comma);
				if (Part.empty() ||
					std::ranges::any_of(Part,
						[](wchar_t C)
						{
							return C < L'0' || C > L'9';
						}))
					return { {}, Error };
				const auto Bytes = Detail::Utf8(Part);
				std::size_t Index = 0;
				const auto Parsed = std::from_chars(Bytes.data(), Bytes.data() + Bytes.size(), Index);
				if (Parsed.ec != std::errc{} || Parsed.ptr != Bytes.data() + Bytes.size() || Index > static_cast<std::uint64_t>(INT64_MAX) ||
					(!Values.empty() && Index <= Values.back()))
					return { {}, Error };
				Values.push_back(Index);
				if (Comma == std::wstring_view::npos)
					break;
				Text.remove_prefix(Comma + 1);
				if (Text.empty())
					return { {}, Error };
			}
			return { TMetadataValue(TIndexSet(Values)), {} };
		}
		if (Kind == TValueKind::Boolean || BooleanMember)
		{
			if (Text != L"true" && Text != L"false")
				return { {}, L"Enter true or false." };
			const TMetadataValue Value(Text == L"true");
			if (BooleanMember)
				return WithMember(Value);
			return { Value, {} };
		}
		if (Kind == TValueKind::String || Kind == TValueKind::Utf16String)
		{
			try
			{
				if (!SingleLine(Text))
					return { {}, L"Enter one line without null characters." };
				if (Kind == TValueKind::String)
					return { TMetadataValue(Detail::Utf8(Text)), {} };
				return { TMetadataValue(std::wstring(Text)), {} };
			}
			catch (const std::invalid_argument&)
			{
				return { {}, L"Enter valid Unicode text." };
			}
		}
		return { {}, L"This property requires a typed collection editor." };
	}
}
